// Headless checks for the core rules: jump heights, ability gates, collisions,
// combat, the boss and saving. No terminal needed.
// Build and run with:  cmake --build build && ctest --test-dir build --output-on-failure
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "../src/CollisionSystem.h"
#include "../src/CombatSystem.h"
#include "../src/Enemy.h"
#include "../src/Player.h"
#include "../src/Projectile.h"
#include "../src/Room.h"
#include "../src/SaveManager.h"
#include "../src/Tuning.h"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? " OK " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

Room loadRoom(const std::string& id) {
    Room r;
    std::string err;
    if (!r.load(std::string(ABYSS_DATA_DIR) + "/" + id + ".txt", id, err)) {
        std::printf("cannot load %s: %s\n", id.c_str(), err.c_str());
        ++failures;
    }
    return r;
}

// Runs the player's part of one game-loop frame.
void frame(Player& p, const Room& room, const CollisionSystem& cs, const FrameInput& in) {
    p.applyInput(in);
    cs.step(p, room, tune::DT);
    p.tickTimers(cs.touchesTile(p.box(), room, tiles::Veil));
}

Player makePlayer(float x, float y, bool dash, bool doubleJump) {
    Player p;
    if (dash) p.unlockDash();
    if (doubleJump) p.unlockDoubleJump();
    p.placeAt(x, y);
    return p;
}

void settle(Player& p, const Room& room, const CollisionSystem& cs) {
    for (int i = 0; i < 30; ++i) frame(p, room, cs, {});
}

float maxRise(bool doubleJump) {
    Room room = loadRoom("room4");   // big open arena
    CollisionSystem cs;
    Player p = makePlayer(30, 15, false, doubleJump);
    settle(p, room, cs);
    float startY = p.y(), best = p.y();
    bool usedSecond = false;
    for (int i = 0; i < 60; ++i) {
        FrameInput in;
        if (i == 0) in.jump = true;
        if (!usedSecond && i > 0 && p.vy() >= 0) {   // second jump at the apex
            in.jump = true;
            usedSecond = true;
        }
        frame(p, room, cs, in);
        best = std::min(best, p.y());
    }
    return startY - best;
}

// Hold right, jump on the given frames, optionally dash; returns the player afterwards.
Player runRight(const std::string& roomId, float x, float y, bool dash, bool dbl, int frames,
                std::initializer_list<int> jumpFrames, int dashFrame = -1) {
    Room room = loadRoom(roomId);
    CollisionSystem cs;
    Player p = makePlayer(x, y, dash, dbl);
    settle(p, room, cs);
    for (int i = 0; i < frames; ++i) {
        FrameInput in;
        in.right = true;
        for (int j : jumpFrames) if (i == j) in.jump = true;
        if (i == dashFrame) in.dash = true;
        frame(p, room, cs, in);
    }
    return p;
}

}  // namespace

int main() {
    // ---------------------------------------------------------------- movement and ability gates
    float single = maxRise(false), twice = maxRise(true);
    std::printf("single jump rises %.2f tiles, double jump %.2f tiles\n", single, twice);
    check(single > 3.1f && single < 4.5f, "single jump clears 3-tile steps but not 5-tile walls");
    check(twice > 6.4f, "double jump clears the 6-tile block in the Drowned Temple");

    {
        Player without = runRight("room3", 45, 15, true, false, 50, {4, 14});
        check(without.y() > 14.5f, "without Double Jump the temple block can't be climbed");
        Player with = runRight("room3", 45, 15, true, true, 50, {4, 14});
        check(with.y() < 9.5f && with.x() > 50, "with Double Jump the player lands on top of the block");
    }
    {
        Player without = runRight("room2", 50, 15, false, false, 60, {});
        check(without.x() < 53.1f, "without Dash the veil blocks the way");
        Player with = runRight("room2", 50, 15, true, false, 40, {}, 2);
        check(with.x() > 55.0f, "dashing passes through the veil");
        Room room = loadRoom("room2");
        CollisionSystem cs;
        check(!cs.touchesTile(with.box(), room, tiles::Veil), "the dash ends clear of the veil");
    }
    {
        Player p = runRight("room1", 42, 15, true, false, 20, {}, 1);
        check(p.x() <= 47.0f + 0.001f, "a dash stops at the pillar instead of passing through it");
    }
    {
        Room room = loadRoom("room1");
        CollisionSystem cs;
        Player p = makePlayer(9, 15, false, false);
        settle(p, room, cs);
        bool reached = false;
        for (int i = 0; i < 40; ++i) {
            FrameInput in;
            in.left = true;
            in.jump = (i == 0);
            frame(p, room, cs, in);
            if (p.y() < 10.5f && p.x() < 8) reached = true;
        }
        check(!reached, "the heart ledge can't be reached with a single jump");
    }

    // ---------------------------------------------------------------- enemies
    {
        Room room = loadRoom("room2");
        CollisionSystem cs;
        Player p;
        PatrolEnemy e;
        e.setPosition(44, 15);
        e.setFacing(-1);
        bool fell = false;
        for (int i = 0; i < 300; ++i) {
            e.think(p, room, cs);
            cs.step(e, room, tune::DT);
            e.tick();
            if (cs.touchesTile(e.box(), room, tiles::Spike)) fell = true;
        }
        check(!fell, "patrol enemies turn back at spike pits");
    }
    {
        Room room = loadRoom("room4");
        CollisionSystem cs;
        Player p = makePlayer(20, 15, false, false);
        Boss boss;
        boss.setPosition(44, 14);
        bool stunned = false;
        float highest = boss.y();
        for (int i = 0; i < 900; ++i) {
            boss.think(p, room, cs);
            cs.step(boss, room, tune::DT);
            boss.tick();
            if (boss.sprite()[0] == "{x}") stunned = true;
            highest = std::min(highest, boss.y());
            if (i % 40 == 0) p.placeAt(p.x() < 30 ? 40.0f : 15.0f, 15);   // the player moves around
        }
        check(boss.awake() && boss.showsHealthBar(), "the Warden wakes and shows its health bar");
        check(stunned, "the Warden's charge ends stunned against a wall");
        check(highest < 12.0f, "the Warden leaps");
        int hits = 0;
        while (boss.isAlive() && hits < 40) {
            boss.takeHit(1, boss.x() - 1);
            for (int i = 0; i < tune::ENEMY_HURT_FRAMES; ++i) boss.tick();
            ++hits;
        }
        check(!boss.isAlive() && hits == boss.maxHp(), "the Warden goes down after 16 damage");
    }

    // ---------------------------------------------------------------- combat and resources
    {
        Player p = makePlayer(10, 15, false, false);
        check(!p.throwKnife().has_value(), "no knife without energy");
        p.gainEnergy(100);
        check(p.energy() == p.maxEnergy(), "energy is capped at the maximum");
        check(p.tryHeal() == Player::HealResult::AlreadyFull, "can't heal at full health");
        p.takeHit(1, 20);
        check(p.hp() == p.maxHp() - 1, "a hit costs 1 HP");
        check(!p.takeHit(1, 20), "invulnerable right after being hit");
        check(p.tryHeal() == Player::HealResult::Healed && p.hp() == p.maxHp() &&
                  p.energy() == p.maxEnergy() - tune::HEAL_COST,
              "healing spends 3 energy for 1 HP");
    }
    {
        // A knife thrown in the open arena flies, then breaks on the far wall.
        Room room = loadRoom("room4");
        CollisionSystem cs;
        Player p = makePlayer(50, 15, false, false);
        p.gainEnergy(1);
        auto knife = p.throwKnife();
        check(knife.has_value() && p.energy() == 0, "throwing a knife spends 1 energy");
        Projectile k = *knife;
        int frames = 0;
        while (k.isAlive() && frames < 100) {
            cs.step(k, room, tune::DT);
            k.update();
            ++frames;
        }
        check(!k.isAlive() && k.x() > 61.0f, "the knife breaks against the wall");
    }
    {
        // CombatSystem: a knife kills a Shade, which fills the energy meter.
        Player p = makePlayer(10, 15, false, false);
        std::vector<std::unique_ptr<Enemy>> enemies;
        enemies.push_back(std::make_unique<ChaserEnemy>());
        enemies.back()->setPosition(13, 15);
        std::vector<Projectile> knives{Projectile(13.4f, 15.5f, 1)};
        CombatSystem combat;
        auto result = combat.resolve(p, enemies, knives);
        check(enemies.empty() && knives.empty() && !result.bossDefeated, "a knife kills a Shade and is used up");
        check(p.energy() == 1, "defeating a Shade gives 1 energy");
    }
    {
        // CombatSystem: defeating the boss is reported.
        Player p = makePlayer(10, 15, false, false);
        std::vector<std::unique_ptr<Enemy>> enemies;
        auto boss = std::make_unique<Boss>();
        boss->setPosition(30, 14);
        for (int i = 0; i < 16; ++i) {
            boss->takeHit(1, 0);
            for (int t = 0; t < tune::ENEMY_HURT_FRAMES; ++t) boss->tick();
        }
        enemies.push_back(std::move(boss));
        std::vector<Projectile> none;
        check(CombatSystem().resolve(p, enemies, none).bossDefeated, "CombatSystem reports the boss's defeat");
    }

    // ---------------------------------------------------------------- saving
    {
        SaveManager sm("abyss_test_save.txt");
        Progress out;
        out.checkpointRoom = "room3";
        out.checkpointX = 7;
        out.checkpointY = 15;
        out.hasDash = true;
        out.maxHp = 6;
        out.collected = {"room1:3:10", "room2:31:9"};
        out.visited = {"room1", "room2", "room3"};
        Progress in;
        check(sm.save(out) && sm.load(in), "save file writes and reads");
        check(in.checkpointRoom == "room3" && in.checkpointX == 7 && in.hasDash && !in.hasDoubleJump &&
                  in.maxHp == 6 && in.collected.size() == 2 && in.visited.size() == 3,
              "saved progress matches");
        std::remove("abyss_test_save.txt");
    }

    std::printf("\n%s (%d failure%s)\n", failures ? "TESTS FAILED" : "ALL TESTS PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
