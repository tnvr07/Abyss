#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "CollisionSystem.h"
#include "CombatSystem.h"
#include "Enemy.h"
#include "Hud.h"
#include "InputHandler.h"
#include "Player.h"
#include "Projectile.h"
#include "Renderer.h"
#include "Room.h"
#include "SaveManager.h"

// Owns the world and runs the game loop. The world is a stack of rooms: you
// start at the bottom of the Abyss and climb up through @up links to daylight. It coordinates the other classes but
// leaves the actual work to them. Each frame does the same five steps:
//   1. read input        (InputHandler)
//   2. update entities   (Player, Enemy)
//   3. gravity/collision (CollisionSystem)
//   4. rooms, hazards, pickups, checkpoints (Game, Player, SaveManager) and fights (CombatSystem)
//   5. draw              (Renderer, Hud)
class Game {
public:
    Game(std::string dataDir, std::string savePath, bool freshStart, bool asciiOnly);
    int run();

private:
    enum class Screen { Title, Playing, Map, Dead, Victory };

    // ---- Setup and rooms
    bool loadWorld(std::string& error);
    void startOrContinue();
    void loadRoom(const std::string& id);
    void enterRoom(const std::string& id, char entryMarker);
    void spawnEnemies();
    std::string pickupId(int tx, int ty) const;
    std::string roomName(const std::string& id) const;

    // ---- One frame of play
    void tick(const FrameInput& in);
    bool changeRoomIfAtEdge();
    void handleHazards();
    void handlePickups();
    void handleCheckpoints();
    void hintAtVeil();
    void rest(int tx, int ty);
    void useEnergy(const FrameInput& in);
    void respawnAtCheckpoint();

    // ---- Drawing
    void draw();
    void updateCamera();
    void drawWorld(int ox, int oy);
    bool needsCompactSprite(int x, int y) const;
    std::vector<Hud::MapRoom> mapRooms() const;

    std::string dataDir_;
    Renderer renderer_;
    InputHandler input_;
    CollisionSystem physics_;
    CombatSystem combat_;
    Hud hud_;
    SaveManager saves_;
    Progress progress_;

    std::map<std::string, Room> rooms_;     // pristine copies, as loaded from disk
    std::vector<std::string> roomOrder_;    // for the map screen
    Room room_;                             // the live copy of the current room
    Player player_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    std::vector<Projectile> projectiles_;

    Screen screen_ = Screen::Title;
    bool running_ = true;
    bool freshStart_ = false;
    bool asciiOnly_ = false;
    bool continued_ = false;
    bool onCheckpointLastFrame_ = false;
    int frame_ = 0;
    int deathTimer_ = 0;
    int veilHintCooldown_ = 0;

    // Camera: the part of the room on screen (rooms can be taller than the terminal)
    int camX_ = 0, camY_ = 0, viewW_ = 0, viewH_ = 0;
    bool snapCamera_ = true;
};
