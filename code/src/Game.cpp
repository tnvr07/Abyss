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

int cell(float v) { return static_cast<int>(std::lround(v)); }
}  // namespace

Game::Game(std::string dataDir, std::string savePath, bool freshStart, bool asciiOnly)
    : dataDir_(std::move(dataDir)), saves_(std::move(savePath)), freshStart_(freshStart), asciiOnly_(asciiOnly) {}

// ------------------------------------------------------------------ setup and rooms

bool Game::loadWorld(std::string& error) {
    // Follow the chain of rooms from room1 through their left/right links.
    std::vector<std::string> pending{"room1"};
    while (!pending.empty()) {
        std::string id = pending.back();
        pending.pop_back();
        if (rooms_.count(id)) continue;
        Room r;
        if (!r.load(dataDir_ + "/" + id + ".txt", id, error)) return false;
        if (!r.leftNeighbour().empty()) pending.push_back(r.leftNeighbour());
        if (!r.rightNeighbour().empty()) pending.push_back(r.rightNeighbour());
        rooms_[id] = r;
    }
    // Left-to-right order for the map screen.
    std::string id = "room1";
    while (!id.empty() && rooms_.count(id) &&
           std::find(roomOrder_.begin(), roomOrder_.end(), id) == roomOrder_.end()) {
        roomOrder_.push_back(id);
        id = rooms_[id].rightNeighbour();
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
    if (progress_.hasDash) player_.unlockDash();
    if (progress_.hasDoubleJump) player_.unlockDoubleJump();
    player_.setMaxHp(progress_.maxHp);
    player_.restoreHealth();

    loadRoom(progress_.checkpointRoom);
    player_.placeAt(progress_.checkpointX, progress_.checkpointY);
    onCheckpointLastFrame_ = true;   // don't "rest" the moment we spawn
    if (continued_) hud_.say("You wake by the lantern in " + room_.name() + ".", 150);
    else hud_.say("You fall into the Abyss... Head right. (A/D move, SPACE jump, J attack)", 200);
}

void Game::loadRoom(const std::string& id) {
    room_ = rooms_.at(id);
    // Pickups already taken stay gone.
    for (int ty = 0; ty < room_.height(); ++ty)
        for (int tx = 0; tx < room_.width(); ++tx)
            if (tiles::isPickup(room_.at(tx, ty)) && progress_.collected.count(pickupId(tx, ty)))
                room_.clearTile(tx, ty);
    progress_.visited.insert(id);
    projectiles_.clear();
    spawnEnemies();
}

void Game::enterRoom(const std::string& id, char entryMarker) {
    loadRoom(id);
    int tx = 2, ty = room_.height() - 3;
    if (!room_.findSpawn(entryMarker, tx, ty)) room_.findSpawn('P', tx, ty);
    player_.placeAt(tx, ty);
    onCheckpointLastFrame_ = false;
    hud_.say("~ " + room_.name() + " ~", 75);
}

void Game::spawnEnemies() {
    enemies_.clear();
    for (const auto& s : room_.spawns()) {
        std::unique_ptr<Enemy> e;
        if (s.kind == 'p') e = std::make_unique<PatrolEnemy>();
        else if (s.kind == 'c') e = std::make_unique<ChaserEnemy>();
        else if (s.kind == 'W' && !progress_.bossDefeated) e = std::make_unique<Boss>();
        if (!e) continue;
        // The marker is the bottom-left cell, so tall enemies stand on the floor.
        e->setPosition(static_cast<float>(s.x), static_cast<float>(s.y) - (e->height() - 1.0f));
        enemies_.push_back(std::move(e));
    }
}

std::string Game::pickupId(int tx, int ty) const {
    return room_.id() + ":" + std::to_string(tx) + ":" + std::to_string(ty);
}

std::string Game::roomName(const std::string& id) const {
    auto it = rooms_.find(id);
    return it == rooms_.end() ? id : it->second.name();
}

// ------------------------------------------------------------------ main loop

int Game::run() {
    std::string error;
    if (!loadWorld(error)) {
        std::cerr << "Abyss: " << error << "\n(Run from the build folder, or pass --data <path to maps>.)\n";
        return 1;
    }
    if (!renderer_.init(asciiOnly_, error)) {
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
        ++frame_;

        next += frameTime;
        auto now = clock::now();
        if (next < now) next = now;   // running behind: don't try to catch up
        std::this_thread::sleep_until(next);
    }

    renderer_.shutdown();
    return 0;
}

void Game::tick(const FrameInput& in) {
    // 2. update the player and enemies (intentions and velocities)
    player_.applyInput(in);
    useEnergy(in);
    for (auto& e : enemies_) e->think(player_, room_, physics_);

    // 3. gravity and collisions
    physics_.step(player_, room_, tune::DT);
    for (auto& e : enemies_) physics_.step(*e, room_, tune::DT);
    for (auto& p : projectiles_) {
        physics_.step(p, room_, tune::DT);
        p.update();
    }

    // 4. rooms, hazards, pickups, checkpoints, then fights
    if (changeRoomIfAtEdge()) return;
    handleHazards();
    handlePickups();
    handleCheckpoints();
    hintAtVeil();
    if (combat_.resolve(player_, enemies_, projectiles_).bossDefeated) {
        progress_.bossDefeated = true;
        saves_.save(progress_);
        screen_ = Screen::Victory;
        return;
    }

    // End of frame: timers
    player_.tickTimers(physics_.touchesTile(player_.box(), room_, tiles::Veil));
    for (auto& e : enemies_) e->tick();
    if (veilHintCooldown_ > 0) --veilHintCooldown_;
    hud_.tick();

    if (!player_.isAlive()) {
        screen_ = Screen::Dead;
        deathTimer_ = 60;
    }
}

bool Game::changeRoomIfAtEdge() {
    if (player_.centerX() >= room_.width() && !room_.rightNeighbour().empty()) {
        enterRoom(room_.rightNeighbour(), 'L');
        return true;
    }
    if (player_.centerX() < 0 && !room_.leftNeighbour().empty()) {
        enterRoom(room_.leftNeighbour(), 'R');
        return true;
    }
    return false;
}

void Game::handleHazards() {
    // A downward strike bounces off spikes; touching them hurts and sends you back.
    bool pogo = player_.attackActive() && player_.isDownAttack() &&
                physics_.touchesTile(player_.attackBox(), room_, tiles::Spike);
    Rect body = shrink(player_.box(), 0.15f);
    if (pogo) {
        player_.bounce();
    } else if (physics_.touchesTile(body, room_, tiles::Spike)) {
        if (player_.touchSpikes())
            hud_.say("The spikes bite! (-1 HP)  Tip: S + J in midair strikes down and bounces.", 120);
    } else if (player_.onGround() && !player_.dashing()) {
        player_.rememberSafeSpot();
    }
}

void Game::handlePickups() {
    Rect body = shrink(player_.box(), 0.15f);
    int tx = 0, ty = 0;
    if (physics_.touchesTile(body, room_, tiles::DashOrb, &tx, &ty)) {
        player_.unlockDash();
        progress_.hasDash = true;
        hud_.say("DASH acquired! Press K to dash. It dodges attacks and passes through veils.", 220);
    } else if (physics_.touchesTile(body, room_, tiles::JumpOrb, &tx, &ty)) {
        player_.unlockDoubleJump();
        progress_.hasDoubleJump = true;
        hud_.say("DOUBLE JUMP acquired! Press SPACE again in midair. High ledges are now in reach.", 220);
    } else if (physics_.touchesTile(body, room_, tiles::Heart, &tx, &ty)) {
        player_.addHeartVessel();
        progress_.maxHp = player_.maxHp();
        hud_.say("A heart vessel! Max HP +1.", 160);
    } else {
        return;
    }
    progress_.collected.insert(pickupId(tx, ty));
    room_.clearTile(tx, ty);
}

void Game::handleCheckpoints() {
    // Resting heals and saves, once per visit.
    int tx = 0, ty = 0;
    bool onCheckpoint = physics_.touchesTile(shrink(player_.box(), 0.15f), room_, tiles::Checkpoint, &tx, &ty);
    if (onCheckpoint && !onCheckpointLastFrame_) rest(tx, ty);
    onCheckpointLastFrame_ = onCheckpoint;
}

void Game::hintAtVeil() {
    if (player_.hasDash() || !player_.hitWall() || veilHintCooldown_ > 0) return;
    Rect reach{player_.x() - 0.3f, player_.y(), player_.width() + 0.6f, player_.height()};
    if (physics_.touchesTile(reach, room_, tiles::Veil)) {
        hud_.say("A shimmering veil blocks the way. Something swift might slip through...", 150);
        veilHintCooldown_ = 150;
    }
}

void Game::rest(int tx, int ty) {
    player_.restoreHealth();
    progress_.checkpointRoom = room_.id();
    progress_.checkpointX = tx;
    progress_.checkpointY = ty;
    if (saves_.save(progress_)) hud_.say("You rest by the lantern. Health restored, progress saved.", 150);
    else hud_.say("You rest by the lantern, but the save file could not be written.", 150);
}

void Game::useEnergy(const FrameInput& in) {
    if (in.knife) {
        if (auto knife = player_.throwKnife()) projectiles_.push_back(*knife);
        else hud_.say("Not enough energy. Defeat enemies to fill the meter.", 90);
    }
    if (in.heal) {
        switch (player_.tryHeal()) {
            case Player::HealResult::Healed: hud_.say("You focus your energy. +1 HP", 60); break;
            case Player::HealResult::AlreadyFull: hud_.say("Already at full health.", 60); break;
            case Player::HealResult::NotEnoughEnergy: hud_.say("Healing needs 3 energy.", 60); break;
        }
    }
}

void Game::respawnAtCheckpoint() {
    loadRoom(progress_.checkpointRoom);
    player_.respawnAt(progress_.checkpointX, progress_.checkpointY);
    onCheckpointLastFrame_ = true;
    screen_ = Screen::Playing;
    hud_.say("You wake by the last lantern.", 100);
}

// ------------------------------------------------------------------ drawing

void Game::draw() {
    renderer_.beginFrame();
    if (renderer_.cols() < MIN_COLS || renderer_.rows() < MIN_ROWS) {
        hud_.drawTooSmall(renderer_, MIN_COLS, MIN_ROWS);
    } else if (screen_ == Screen::Title) {
        hud_.drawTitle(renderer_, frame_, continued_ ? roomName(progress_.checkpointRoom) : "");
    } else {
        int ox = std::max(0, (renderer_.cols() - room_.width()) / 2);
        int oy = HUD_ROWS;
        hud_.drawStatus(renderer_, ox, room_, player_, enemies_);
        drawWorld(ox, oy);
        hud_.drawFooter(renderer_, ox, oy + room_.height());

        if (screen_ == Screen::Map) hud_.drawMap(renderer_, mapRooms());
        if (screen_ == Screen::Dead)
            hud_.drawPanel(renderer_, {"YOU WERE CLAIMED BY THE ABYSS", "", "Returning to the last lantern..."},
                           Color::Enemy);
        if (screen_ == Screen::Victory)
            hud_.drawPanel(renderer_, {"THE WARDEN FALLS", "",
                                       "You have conquered this slice of the Abyss.",
                                       "Thanks for playing the prototype!", "",
                                       "ENTER keep exploring      Q quit"},
                           Color::Checkpoint);
    }
    renderer_.endFrame();
}

void Game::drawWorld(int ox, int oy) {
    Renderer& r = renderer_;
    r.drawRoom(room_, ox, oy, frame_);

    for (const auto& e : enemies_) r.drawSprite(ox + cell(e->x()), oy + cell(e->y()), e->sprite(), e->color());
    for (const auto& p : projectiles_) r.drawSprite(ox + cell(p.x()), oy + cell(p.y()), p.sprite(), p.color());

    int px = ox + cell(player_.x()), py = oy + cell(player_.y());
    int dir = player_.facing();
    if (player_.dashing()) {
        r.drawChar(px - dir, py, '-', Color::Energy, false);
        r.drawChar(px - 2 * dir, py, '-', Color::HudDim, false);
    }
    r.drawSprite(px, py, player_.sprite(), player_.color());

    if (player_.attackActive()) {
        bool heavy = player_.isHeavyAttack();
        if (player_.isDownAttack()) r.drawText(px - 1, py + 1, "\\V/", Color::Slash, true);
        else if (dir > 0) r.drawText(px + 1, py, heavy ? "=)>" : "-)", Color::Slash, true);
        else r.drawText(px - (heavy ? 3 : 2), py, heavy ? "<(=" : "(-", Color::Slash, true);
    }
}

std::vector<Hud::MapRoom> Game::mapRooms() const {
    std::vector<Hud::MapRoom> out;
    for (const auto& id : roomOrder_) {
        out.push_back({roomName(id), progress_.visited.count(id) > 0, id == room_.id(),
                       id == progress_.checkpointRoom});
    }
    return out;
}
