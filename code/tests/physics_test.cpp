// Headless checks for the core rules: jump heights, ability gates, collisions and saving.
// Build and run with:  cmake --build build && ctest --test-dir build --output-on-failure
#include <cmath>
#include <cstdio>
#include <string>

#include "../src/CollisionSystem.h"
#include "../src/Enemy.h"
#include "../src/Player.h"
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

// Runs one frame of the player's part of the game loop.
void frame(Player& p, const Room& room, const CollisionSystem& cs, const FrameInput& in) {
    p.applyInput(in);
    cs.step(p, room, tune::DT);
    p.tickTimers(cs.touchesTile(p.box(), room, tiles::Veil));
}

void settle(Player& p, const Room& room, const CollisionSystem& cs) {
    for (int i = 0; i < 30; ++i) frame(p, room, cs, {});
}

float maxRise(bool doubleJump) {
    Room room = loadRoom("room4");   // big open arena
    CollisionSystem cs;
    Player p;
    p.hasDoubleJump = doubleJump;
    p.x = 30;
    p.y = 15;
    settle(p, room, cs);
    float startY = p.y, best = p.y;
    bool usedSecond = false;
    for (int i = 0; i < 60; ++i) {
        FrameInput in;
        if (i == 0) in.jump = true;
        if (!usedSecond && i > 0 && p.vy >= 0) {   // second jump at the apex
            in.jump = true;
            usedSecond = true;
        }
        frame(p, room, cs, in);
        best = std::min(best, p.y);
    }
    return startY - best;
}

// Hold right and jump at the given frames; returns where the player ends up.
Player runAt(const std::string& roomId, float x, float y, bool dash, bool dbl, int frames,
             std::initializer_list<int> jumpFrames, int dashFrame = -1) {
    Room room = loadRoom(roomId);
    CollisionSystem cs;
    Player p;
    p.hasDash = dash;
    p.hasDoubleJump = dbl;
    p.x = x;
    p.y = y;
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
    // Jump heights decide which ledges are reachable.
    float single = maxRise(false), twice = maxRise(true);
    std::printf("single jump rises %.2f tiles, double jump %.2f tiles\n", single, twice);
    check(single > 3.1f && single < 4.5f, "single jump clears 3-tile steps but not 5-tile walls");
    check(twice > 6.4f, "double jump clears the 6-tile block in the Drowned Temple");

    // Drowned Temple: the raised exit block needs Double Jump.
    {
        Player without = runAt("room3", 45, 15, true, false, 50, {4, 14});
        check(without.y > 14.5f, "without Double Jump the temple block can't be climbed");
        Player with = runAt("room3", 45, 15, true, true, 50, {4, 14});
        check(with.y < 9.5f && with.x > 50, "with Double Jump the player lands on top of the block");
    }

    // Old Mine: the energy veil needs Dash, and a dash never ends inside it.
    {
        Player without = runAt("room2", 50, 15, false, false, 60, {});
        check(without.x < 53.1f, "without Dash the veil blocks the way");
        Player with = runAt("room2", 50, 15, true, false, 40, {}, 2);
        check(with.x > 55.0f, "dashing passes through the veil");
        Room room = loadRoom("room2");
        CollisionSystem cs;
        check(!cs.touchesTile(with.box(), room, tiles::Veil), "the dash ends clear of the veil");
    }

    // Dashing at a solid wall stops at the wall (no tunnelling).
    {
        Player p = runAt("room1", 42, 15, true, false, 20, {}, 1);
        check(p.x <= 47.0f + 0.001f, "a dash stops at the pillar instead of passing through it");
    }

    // Sunken Gate: the heart ledge is out of reach of a single jump.
    {
        Player p = runAt("room1", 9, 15, false, false, 1, {});
        Room room = loadRoom("room1");
        CollisionSystem cs;
        p.facing = -1;
        bool reached = false;
        for (int i = 0; i < 40; ++i) {
            FrameInput in;
            in.left = true;
            in.jump = (i == 0);
            frame(p, room, cs, in);
            if (p.y < 10.5f && p.x < 8) reached = true;
        }
        check(!reached, "the heart ledge can't be reached with a single jump");
    }

    // A patrolling enemy turns around before walking into spikes.
    {
        Room room = loadRoom("room2");
        CollisionSystem cs;
        Player p;
        PatrolEnemy e;
        e.x = 44;
        e.y = 15;
        e.facing = -1;
        bool fell = false;
        for (int i = 0; i < 300; ++i) {
            e.think(p, room, cs);
            cs.step(e, room, tune::DT);
            e.tick();
            if (cs.touchesTile(e.box(), room, tiles::Spike)) fell = true;
        }
        check(!fell, "patrol enemies turn back at spike pits");
    }

    // The Warden wakes up, charges into a wall (stunned), leaps, and can be beaten.
    {
        Room room = loadRoom("room4");
        CollisionSystem cs;
        Player p;
        p.x = 20;
        p.y = 15;
        Boss boss;
        boss.x = 44;
        boss.y = 14;
        bool stunned = false, leapt = false;
        float lowestY = boss.y;
        for (int i = 0; i < 900; ++i) {
            boss.think(p, room, cs);
            cs.step(boss, room, tune::DT);
            boss.tick();
            if (boss.sprite()[0] == "{x}") stunned = true;
            lowestY = std::min(lowestY, boss.y);
            if (i % 40 == 0) p.x = (p.x < 30) ? 40.0f : 15.0f;   // the player moves around
        }
        leapt = lowestY < 12.0f;
        check(boss.awake(), "the Warden wakes when the player enters the arena");
        check(stunned, "the Warden's charge ends stunned against a wall");
        check(leapt, "the Warden leaps");
        int hits = 0;
        while (boss.alive && hits < 40) {
            boss.takeHit(1, boss.x - 1);
            for (int i = 0; i < tune::ENEMY_HURT_FRAMES; ++i) boss.tick();
            ++hits;
        }
        check(!boss.alive && hits == boss.maxHp, "the Warden goes down after 16 damage");
    }

    // Saves survive a round trip through the text file.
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
