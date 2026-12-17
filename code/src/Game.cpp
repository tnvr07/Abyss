#include "Game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

#include "Tuning.h"

namespace {
constexpr int HUD_ROWS = 2;
constexpr int MIN_COLS = 66;
constexpr int MIN_ROWS = 24;

int screenX(float v) { return static_cast<int>(std::lround(v)); }
}  // namespace

Game::Game(std::string dataDir, std::string savePath, bool freshStart)
    : dataDir_(std::move(dataDir)), saves_(std::move(savePath)), freshStart_(freshStart) {}

// ------------------------------------------------------------------ setup

bool Game::loadWorld(std::string& error) {
    // Follow the chain of rooms from room1 through their left/right links.
    std::vector<std::string> pending{"room1"};
    while (!pending.empty()) {
        std::string id = pending.back();
        pending.pop_back();
        if (rooms_.count(id)) continue;
        Room r;
        if (!r.load(dataDir_ + "/" + id + ".txt", id, error)) return false;
        if (!r.left.empty()) pending.push_back(r.left);
        if (!r.right.empty()) pending.push_back(r.right);
        rooms_[id] = r;
    }
    // Left-to-right order for the map screen.
    std::string id = "room1";
    while (!id.empty() && rooms_.count(id) &&
           std::find(roomOrder_.begin(), roomOrder_.end(), id) == roomOrder_.end()) {
        roomOrder_.push_back(id);
        id = rooms_[id].right;
    }
    return true;
}

void Game::startOrContinue() {
    Progress loaded;
    if (!freshStart_ && saves_.load(loaded) && rooms_.count(loaded.checkpointRoom)) {
        progress_ = loaded;
        continued_ = true;
    } else {
        progress_ = Progress{};
        int tx = 2, ty = 2;
        rooms_["room1"].findSpawn('P', tx, ty);
        progress_.checkpointX = tx;
        progress_.checkpointY = ty;
    }
    player_.hasDash = progress_.hasDash;
    player_.hasDoubleJump = progress_.hasDoubleJump;
    player_.maxHp = player_.hp = progress_.maxHp;

    loadRoom(progress_.checkpointRoom);
    placePlayer(progress_.checkpointX, progress_.checkpointY);
    onCheckpointLastFrame_ = true;   // don't "rest" the moment we spawn
    if (continued_) say("You wake by the lantern in " + room_.name + ".", 150);
    else say("You fall into the Abyss... Head right. (A/D move, SPACE jump, J attack)", 200);
}

void Game::loadRoom(const std::string& id) {
    room_ = rooms_.at(id);
    // Pickups already taken stay gone.
    for (int ty = 0; ty < room_.height; ++ty)
        for (int tx = 0; tx < room_.width; ++tx)
            if (tiles::isPickup(room_.at(tx, ty)) && progress_.collected.count(pickupId(tx, ty)))
                room_.set(tx, ty, tiles::Empty);
    progress_.visited.insert(id);
    knives_.clear();
    spawnEnemies();
}

void Game::enterRoom(const std::string& id, char entryMarker) {
    loadRoom(id);
    int tx = 2, ty = room_.height - 3;
    if (!room_.findSpawn(entryMarker, tx, ty)) room_.findSpawn('P', tx, ty);
    placePlayer(tx, ty);
    onCheckpointLastFrame_ = false;
    say("~ " + room_.name + " ~", 75);
}

void Game::placePlayer(float x, float y) {
    player_.x = player_.safeX = x;
    player_.y = player_.safeY = y;
    player_.resetMotion();
}

void Game::spawnEnemies() {
    enemies_.clear();
    for (const auto& s : room_.spawns) {
        std::unique_ptr<Enemy> e;
        if (s.kind == 'p') e = std::make_unique<PatrolEnemy>();
        else if (s.kind == 'c') e = std::make_unique<ChaserEnemy>();
        else if (s.kind == 'W' && !progress_.bossDefeated) e = std::make_unique<Boss>();
        if (!e) continue;
        e->x = static_cast<float>(s.x);
        e->y = static_cast<float>(s.y) - (e->h - 1.0f);   // marker is the bottom-left cell
        enemies_.push_back(std::move(e));
    }
}

// ------------------------------------------------------------------ main loop

int Game::run() {
    std::string error;
    if (!loadWorld(error)) {
        std::cerr << "Abyss: " << error << "\n(Run from the build folder, or pass --data <path to maps>.)\n";
        return 1;
    }
    if (!renderer_.init(error)) {
        std::cerr << "Abyss: " << error << '\n';
        return 1;
    }
    startOrContinue();

    using clock = std::chrono::steady_clock;
    const auto frameTime = std::chrono::microseconds(1000000 / tune::FPS);
    auto next = clock::now();

    while (running_) {
        FrameInput in = input_.poll(renderer_);                    // 1. read input
        if (in.quit) running_ = false;

        bool fits = renderer_.cols() >= MIN_COLS && renderer_.rows() >= MIN_ROWS;
        if (fits) {
            switch (screen_) {
                case Screen::Title:
                    if (in.any && !in.quit) screen_ = Screen::Playing;
                    break;
                case Screen::Playing:
                    if (in.map) screen_ = Screen::Map;
                    else tick(in);                                 // 2-4
                    break;
                case Screen::Map:
                    if (in.map || in.confirm) screen_ = Screen::Playing;
                    break;
                case Screen::Dead:
                    if (--deathTimer_ <= 0) respawnAtCheckpoint();
                    break;
                case Screen::Victory:
                    if (in.confirm) screen_ = Screen::Playing;
                    break;
            }
        }
        draw();                                                    // 5. draw

        next += frameTime;
        auto now = clock::now();
        if (next < now) next = now;   // running behind: don't try to catch up
        std::this_thread::sleep_until(next);
    }

    renderer_.shutdown();
    return 0;
}

void Game::tick(const FrameInput& in) {
    ++frame_;

    // 2. update the player and enemies (intentions and velocities)
    player_.applyInput(in);
    if (in.knife) throwKnife();
    if (in.heal) heal();
    for (auto& e : enemies_) e->think(player_, room_, physics_);

    // 3. gravity and collisions
    physics_.step(player_, room_, tune::DT);
    for (auto& e : enemies_) physics_.step(*e, room_, tune::DT);
    updateKnives();

    // 4. rooms, hazards, pickups, checkpoints, combat
    updateWorld();
}

void Game::updateKnives() {
    for (auto& k : knives_) {
        if (!k.alive) continue;
        for (int i = 0; i < 2 && k.alive; ++i) {
            k.x += k.vx * tune::DT * 0.5f;
            int tx = static_cast<int>(std::floor(k.x)), ty = static_cast<int>(std::floor(k.y));
            char c = room_.at(tx, ty);
            if (!room_.inside(tx, ty) || tiles::isSolid(c) || c == tiles::Veil) k.alive = false;
        }
        if (--k.life <= 0) k.alive = false;
    }
}

void Game::updateWorld() {
    // Room transitions through open edges
    if (player_.centerX() >= room_.width && !room_.right.empty()) {
        enterRoom(room_.right, 'L');
        return;
    }
    if (player_.centerX() < 0 && !room_.left.empty()) {
        enterRoom(room_.left, 'R');
        return;
    }

    handleTiles();
    resolveCombat();
    if (screen_ != Screen::Playing) return;   // boss just died

    // Remember the last safe footing so spikes can send the player back to it.
    Rect body = shrink(player_.box(), 0.15f);
    if (player_.onGround && !player_.dashing() && !physics_.touchesTile(body, room_, tiles::Spike)) {
        player_.safeX = player_.x;
        player_.safeY = player_.y;
    }

    player_.tickTimers(physics_.touchesTile(player_.box(), room_, tiles::Veil));
    for (auto& e : enemies_) e->tick();
    knives_.erase(std::remove_if(knives_.begin(), knives_.end(), [](const Knife& k) { return !k.alive; }),
                  knives_.end());
    if (veilHintCooldown_ > 0) --veilHintCooldown_;
    if (messageTimer_ > 0) --messageTimer_;

    if (player_.hp <= 0) {
        player_.hp = 0;
        screen_ = Screen::Dead;
        deathTimer_ = 60;
    }
}

void Game::handleTiles() {
    Rect body = shrink(player_.box(), 0.15f);

    // Spikes: a downward strike bounces off them; touching them hurts.
    bool pogo = player_.attackActive() && player_.downAttack &&
                physics_.touchesTile(player_.attackBox(), room_, tiles::Spike);
    if (pogo) {
        player_.bounce();
    } else if (!player_.dashing() && physics_.touchesTile(body, room_, tiles::Spike)) {
        if (player_.invuln == 0) {
            player_.hp -= 1;
            player_.invuln = tune::PLAYER_INVULN;
            say("The spikes bite! (-1 HP)  Tip: S + J in midair strikes down and bounces.", 120);
        }
        placePlayer(player_.safeX, player_.safeY);
    }

    // Pickups
    int tx = 0, ty = 0;
    if (physics_.touchesTile(body, room_, tiles::DashOrb, &tx, &ty)) {
        player_.hasDash = progress_.hasDash = true;
        say("DASH acquired! Press K to dash. It dodges attacks and passes through veils.", 220);
    } else if (physics_.touchesTile(body, room_, tiles::JumpOrb, &tx, &ty)) {
        player_.hasDoubleJump = progress_.hasDoubleJump = true;
        say("DOUBLE JUMP acquired! Press SPACE again in midair. High ledges are now in reach.", 220);
    } else if (physics_.touchesTile(body, room_, tiles::Heart, &tx, &ty)) {
        progress_.maxHp += 1;
        player_.maxHp = progress_.maxHp;
        player_.hp = player_.maxHp;
        say("A heart vessel! Max HP +1.", 160);
    } else {
        tx = -1;
    }
    if (tx >= 0) {
        progress_.collected.insert(pickupId(tx, ty));
        room_.set(tx, ty, tiles::Empty);
    }

    // Checkpoints: resting heals and saves (once per visit).
    bool onCheckpoint = physics_.touchesTile(body, room_, tiles::Checkpoint, &tx, &ty);
    if (onCheckpoint && !onCheckpointLastFrame_) rest(tx, ty);
    onCheckpointLastFrame_ = onCheckpoint;

    // A hint when the player bumps a veil without the Dash.
    if (!player_.hasDash && player_.hitWall && veilHintCooldown_ == 0) {
        Rect reach{player_.x - 0.3f, player_.y, player_.w + 0.6f, player_.h};
        if (physics_.touchesTile(reach, room_, tiles::Veil)) {
            say("A shimmering veil blocks the way. Something swift might slip through...", 150);
            veilHintCooldown_ = 150;
        }
    }
}

void Game::resolveCombat() {
    // Player's sword
    if (player_.attackActive()) {
        Rect hitbox = player_.attackBox();
        for (auto& e : enemies_) {
            if (!e->alive || !overlaps(hitbox, e->box())) continue;
            if (e->takeHit(player_.heavy ? 2 : 1, player_.centerX()) && player_.downAttack) player_.bounce();
        }
    }

    // Throwing knives
    for (auto& k : knives_) {
        if (!k.alive) continue;
        Rect kb{k.x - 0.3f, k.y - 0.2f, 0.6f, 0.4f};
        for (auto& e : enemies_) {
            if (e->alive && overlaps(kb, e->box()) && e->takeHit(1, k.x - k.vx)) {
                k.alive = false;
                break;
            }
        }
    }

    // Touching an enemy hurts
    Rect body = shrink(player_.box(), 0.1f);
    for (auto& e : enemies_) {
        if (e->alive && overlaps(body, shrink(e->box(), 0.1f))) player_.hurt(e->contactDamage, e->centerX());
    }

    // Defeated enemies fill the energy meter; the boss ends the demo.
    for (auto& e : enemies_) {
        if (e->alive) continue;
        if (e->isBoss()) {
            progress_.bossDefeated = true;
            saves_.save(progress_);
            screen_ = Screen::Victory;
        } else {
            player_.energy = std::min(tune::MAX_ENERGY, player_.energy + e->energyReward);
        }
    }
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(), [](const auto& e) { return !e->alive; }),
                   enemies_.end());
}

void Game::rest(int tx, int ty) {
    player_.hp = player_.maxHp;
    progress_.checkpointRoom = room_.id;
    progress_.checkpointX = tx;
    progress_.checkpointY = ty;
    if (saves_.save(progress_)) say("You rest by the lantern. Health restored, progress saved.", 150);
    else say("You rest by the lantern, but the save file could not be written.", 150);
}

void Game::throwKnife() {
    if (player_.energy < tune::KNIFE_COST) {
        say("Not enough energy. Defeat enemies to fill the meter.", 90);
        return;
    }
    player_.energy -= tune::KNIFE_COST;
    knives_.push_back({player_.centerX() + player_.facing * 0.6f, player_.centerY(),
                       player_.facing * tune::KNIFE_SPEED, tune::KNIFE_LIFE});
}

void Game::heal() {
    if (player_.hp >= player_.maxHp) say("Already at full health.", 60);
    else if (player_.energy < tune::HEAL_COST) say("Healing needs 3 energy.", 60);
    else {
        player_.energy -= tune::HEAL_COST;
        player_.hp += 1;
        say("You focus your energy. +1 HP", 60);
    }
}

void Game::respawnAtCheckpoint() {
    loadRoom(progress_.checkpointRoom);
    placePlayer(progress_.checkpointX, progress_.checkpointY);
    player_.hp = player_.maxHp;
    player_.invuln = tune::PLAYER_INVULN;
    onCheckpointLastFrame_ = true;
    screen_ = Screen::Playing;
    say("You wake by the last lantern.", 100);
}

void Game::say(const std::string& text, int frames) {
    message_ = text;
    messageTimer_ = frames;
}

std::string Game::pickupId(int tx, int ty) const {
    return room_.id + ":" + std::to_string(tx) + ":" + std::to_string(ty);
}

std::string Game::roomName(const std::string& id) const {
    auto it = rooms_.find(id);
    return it == rooms_.end() ? id : it->second.name;
}

// ------------------------------------------------------------------ drawing

void Game::draw() {
    renderer_.beginFrame();
    if (renderer_.cols() < MIN_COLS || renderer_.rows() < MIN_ROWS) {
        renderer_.drawText(0, 0, "Abyss needs a terminal of at least 66 x 24.", Color::Warn, true);
        renderer_.drawText(0, 1, "Please enlarge this window (80 x 24 is ideal). Q quits.", Color::Hud);
        renderer_.endFrame();
        return;
    }
    if (screen_ == Screen::Title) {
        drawTitle();
    } else {
        drawPlay();
        if (screen_ == Screen::Map) drawMapOverlay();
        if (screen_ == Screen::Dead)
            drawCenteredPanel({"YOU WERE CLAIMED BY THE ABYSS", "", "Returning to the last lantern..."}, Color::Enemy);
        if (screen_ == Screen::Victory)
            drawCenteredPanel({"THE WARDEN FALLS", "",
                               "You have conquered this slice of the Abyss.",
                               "Thanks for playing the prototype!", "",
                               "ENTER keep exploring      Q quit"},
                              Color::Checkpoint);
    }
    renderer_.endFrame();
}

void Game::drawTitle() {
    static const std::vector<std::string> logo = {
        "    _    ____  __   __ ____  ____ ",
        "   / \\  | __ ) \\ \\ / // ___|/ ___|",
        "  / _ \\ |  _ \\  \\ V / \\___ \\\\___ \\",
        " / ___ \\| |_) |  | |   ___) |___) |",
        "/_/   \\_\\____/   |_|  |____/|____/ ",
    };
    int cx = renderer_.cols() / 2;
    int y = std::max(1, renderer_.rows() / 2 - 8);
    for (size_t i = 0; i < logo.size(); ++i)
        renderer_.drawText(cx - static_cast<int>(logo[i].size()) / 2, y + static_cast<int>(i), logo[i], Color::Title, true);

    auto center = [&](int row, const std::string& s, Color c, bool bold = false) {
        renderer_.drawText(cx - static_cast<int>(s.size()) / 2, row, s, c, bold);
    };
    y += static_cast<int>(logo.size()) + 1;
    center(y++, "a terminal Metroidvania  -  playable prototype", Color::Hud);
    y++;
    center(y++, "A/D or arrows move    SPACE jump    J attack    S+J (air) down strike", Color::HudDim, true);
    center(y++, "K dash    L throw knife    H heal    M map    Q quit", Color::HudDim, true);
    y++;
    if (continued_) center(y++, "Save found: continuing from " + roomName(progress_.checkpointRoom) + "  (run with --new to restart)", Color::Warn);
    y++;
    if ((frame_++ / 15) % 2 == 0) center(y, "Press any key to descend", Color::Player, true);
}

void Game::drawPlay() {
    int ox = std::max(0, (renderer_.cols() - room_.width) / 2);
    int oy = HUD_ROWS;
    drawHud(ox);
    renderer_.drawRoom(room_, ox, oy, frame_);

    for (const auto& e : enemies_)
        renderer_.drawSprite(ox + screenX(e->x), oy + screenX(e->y), e->sprite(), e->color());

    for (const auto& k : knives_)
        renderer_.drawChar(ox + screenX(k.x), oy + static_cast<int>(std::floor(k.y)), k.vx > 0 ? '>' : '<', Color::Knife, true);

    int px = ox + screenX(player_.x), py = oy + screenX(player_.y);
    if (player_.dashing()) {
        renderer_.drawChar(px - player_.facing, py, '-', Color::DashOrb, false);
        renderer_.drawChar(px - 2 * player_.facing, py, '-', Color::HudDim, false);
    }
    renderer_.drawSprite(px, py, player_.sprite(), player_.color());

    if (player_.attackActive()) {
        if (player_.downAttack) {
            renderer_.drawText(px - 1, py + 1, "\\V/", Color::Slash, true);
        } else if (player_.facing > 0) {
            renderer_.drawText(px + 1, py, player_.heavy ? "=)>" : "-)", Color::Slash, true);
        } else {
            renderer_.drawText(px - (player_.heavy ? 3 : 2), py, player_.heavy ? "<(=" : "(-", Color::Slash, true);
        }
    }

    int below = oy + room_.height;
    if (messageTimer_ > 0) renderer_.drawText(ox, below, message_, Color::Warn, true);
    renderer_.drawText(ox, below + 1, "A/D move  SPC jump  J attack  K dash  L knife  H heal  M map  Q quit",
                       Color::HudDim, true);
}

void Game::drawHud(int ox) {
    int x = ox;
    renderer_.drawText(x, 0, "ABYSS", Color::Title, true);
    x += 7;
    renderer_.drawText(x, 0, room_.name, Color::Hud, true);

    // Right side: health and energy
    std::string hpLabel = "HP ";
    std::string enLabel = "  EN ";
    int width = static_cast<int>(hpLabel.size() + player_.maxHp + enLabel.size() + tune::MAX_ENERGY);
    int rx = ox + room_.width - width;
    renderer_.drawText(rx, 0, hpLabel, Color::Hud);
    rx += static_cast<int>(hpLabel.size());
    for (int i = 0; i < player_.maxHp; ++i)
        renderer_.drawChar(rx++, 0, i < player_.hp ? 'o' : '.', i < player_.hp ? Color::Heart : Color::HudDim, true);
    renderer_.drawText(rx, 0, enLabel, Color::Hud);
    rx += static_cast<int>(enLabel.size());
    for (int i = 0; i < tune::MAX_ENERGY; ++i)
        renderer_.drawChar(rx++, 0, i < player_.energy ? '|' : '.', i < player_.energy ? Color::DashOrb : Color::HudDim, true);

    // Second row: abilities, and the boss bar when one is awake
    renderer_.drawText(ox, 1, "[DASH]", player_.hasDash ? Color::DashOrb : Color::HudDim, true);
    renderer_.drawText(ox + 7, 1, "[DOUBLE JUMP]", player_.hasDoubleJump ? Color::JumpOrb : Color::HudDim, true);
    for (const auto& e : enemies_) {
        auto* boss = dynamic_cast<Boss*>(e.get());
        if (!boss || !boss->awake()) continue;
        std::string label = boss->name + (boss->enraged() ? " (enraged) " : " ");
        int bx = ox + room_.width - static_cast<int>(label.size()) - boss->maxHp;
        renderer_.drawText(bx, 1, label, Color::Boss, true);
        bx += static_cast<int>(label.size());
        for (int i = 0; i < boss->maxHp; ++i)
            renderer_.drawChar(bx++, 1, i < boss->hp ? '#' : '.', i < boss->hp ? Color::Boss : Color::HudDim, true);
    }
}

void Game::drawMapOverlay() {
    // One box per room, linked left to right. Unvisited rooms stay hidden.
    std::vector<std::string> labels;
    size_t inner = 3;
    for (const auto& id : roomOrder_) {
        std::string label = progress_.visited.count(id) ? roomName(id) : "???";
        inner = std::max(inner, label.size() + 2);
        labels.push_back(label);
    }
    int boxW = static_cast<int>(inner) + 2;
    int gap = 3;
    int n = static_cast<int>(labels.size());
    int total = n * boxW + (n - 1) * gap;
    bool horizontal = total + 4 <= renderer_.cols();

    int panelW = horizontal ? total + 4 : boxW + 4;
    int panelH = horizontal ? 10 : n * 4 + 5;
    int px = (renderer_.cols() - panelW) / 2, py = std::max(0, (renderer_.rows() - panelH) / 2);
    renderer_.drawPanel(px, py, panelW, panelH, Color::Hud);
    renderer_.drawText(px + 2, py + 1, "MAP OF THE ABYSS", Color::Title, true);

    for (int i = 0; i < n; ++i) {
        const std::string& id = roomOrder_[i];
        int bx = horizontal ? px + 2 + i * (boxW + gap) : px + 2;
        int by = horizontal ? py + 3 : py + 3 + i * 4;
        bool here = id == room_.id;
        Color c = here ? Color::Player : progress_.visited.count(id) ? Color::Hud : Color::HudDim;
        renderer_.drawText(bx, by, "+" + std::string(boxW - 2, '-') + "+", c, here);
        std::string padded = " " + labels[i];
        padded.resize(boxW - 2, ' ');
        renderer_.drawText(bx, by + 1, "|" + padded + "|", c, here);
        std::string marks = here ? " @ you" : "";
        if (id == progress_.checkpointRoom) marks += " !";
        marks.resize(boxW - 2, ' ');
        renderer_.drawText(bx, by + 2, "|" + marks + "|", c, here);
        renderer_.drawText(bx, by + 3, "+" + std::string(boxW - 2, '-') + "+", c, here);
        if (i + 1 < n) {
            if (horizontal) renderer_.drawText(bx + boxW, by + 1, std::string(gap, '-'), Color::Hud);
            else renderer_.drawChar(bx + boxW / 2, by + 4, '|', Color::Hud);
        }
    }
    int legendY = horizontal ? py + 8 : py + panelH - 2;
    renderer_.drawText(px + 2, legendY, "@ you are here   ! last lantern   M or ENTER to close", Color::HudDim, true);
}

void Game::drawCenteredPanel(const std::vector<std::string>& lines, Color color) {
    size_t w = 0;
    for (const auto& l : lines) w = std::max(w, l.size());
    int panelW = static_cast<int>(w) + 6, panelH = static_cast<int>(lines.size()) + 4;
    int px = (renderer_.cols() - panelW) / 2, py = (renderer_.rows() - panelH) / 2;
    renderer_.drawPanel(px, py, panelW, panelH, color);
    for (size_t i = 0; i < lines.size(); ++i) {
        int lx = px + (panelW - static_cast<int>(lines[i].size())) / 2;
        renderer_.drawText(lx, py + 2 + static_cast<int>(i), lines[i], i == 0 ? color : Color::Hud, i == 0);
    }
}
