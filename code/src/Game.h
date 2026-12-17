#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "CollisionSystem.h"
#include "Enemy.h"
#include "InputHandler.h"
#include "Player.h"
#include "Renderer.h"
#include "Room.h"
#include "SaveManager.h"

struct Knife {
    float x, y, vx;
    int life;
    bool alive = true;
};

// Owns the world and runs the game loop. Each frame does the same five steps:
//   1. read input        (InputHandler)
//   2. update entities   (Player, Enemy)
//   3. gravity/collision (CollisionSystem)
//   4. rooms, hazards, pickups, checkpoints, combat (Player, SaveManager)
//   5. draw              (Renderer)
class Game {
public:
    Game(std::string dataDir, std::string savePath, bool freshStart);
    int run();

private:
    enum class Screen { Title, Playing, Map, Dead, Victory };

    bool loadWorld(std::string& error);
    void startOrContinue();
    void loadRoom(const std::string& id);
    void enterRoom(const std::string& id, char entryMarker);
    void placePlayer(float x, float y);
    void spawnEnemies();

    void tick(const FrameInput& in);
    void updateKnives();
    void updateWorld();
    void handleTiles();
    void resolveCombat();
    void rest(int tx, int ty);
    void throwKnife();
    void heal();
    void respawnAtCheckpoint();
    void say(const std::string& text, int frames = 120);
    std::string pickupId(int tx, int ty) const;
    std::string roomName(const std::string& id) const;

    void draw();
    void drawTitle();
    void drawPlay();
    void drawHud(int ox);
    void drawMapOverlay();
    void drawCenteredPanel(const std::vector<std::string>& lines, Color color);

    std::string dataDir_;
    Renderer renderer_;
    InputHandler input_;
    CollisionSystem physics_;
    SaveManager saves_;
    Progress progress_;

    std::map<std::string, Room> rooms_;     // pristine copies, as loaded from disk
    std::vector<std::string> roomOrder_;    // for the map screen
    Room room_;                             // the live copy of the current room
    Player player_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    std::vector<Knife> knives_;

    Screen screen_ = Screen::Title;
    bool running_ = true;
    bool freshStart_ = false;
    bool continued_ = false;
    bool onCheckpointLastFrame_ = false;
    int frame_ = 0;
    int deathTimer_ = 0;
    int veilHintCooldown_ = 0;
    std::string message_;
    int messageTimer_ = 0;
};
