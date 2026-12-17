#pragma once

// Every gameplay number lives here so the feel of the game can be tuned in one place.
// Units: distances are in tiles, speeds in tiles per second, timers in frames.
namespace tune {

constexpr int   FPS = 30;                 // proposal: about 20-30 updates per second
constexpr float DT = 1.0f / FPS;

// Physics
constexpr float GRAVITY = 64.0f;
constexpr float MAX_FALL = 28.0f;
constexpr float JUMP_SPEED = 23.0f;       // single jump rises about 3.7 tiles
constexpr float BOUNCE_SPEED = 21.5f;     // pogo bounce off an enemy or spikes
constexpr float RUN_SPEED = 12.0f;

// Terminals send a key once, pause, then repeat it. Movement is held for a few
// frames after each key event so holding a key feels continuous.
constexpr int MOVE_HOLD_FIRST = 10;
constexpr int MOVE_HOLD_REPEAT = 4;
constexpr int DOWN_AIM_FRAMES = 8;
constexpr int COYOTE_FRAMES = 4;          // jump still allowed just after leaving a ledge

// Dash
constexpr float DASH_SPEED = 32.0f;       // 6 frames => about 6.4 tiles
constexpr int   DASH_FRAMES = 6;
constexpr int   DASH_COOLDOWN = 12;

// Combat
constexpr int ATTACK_FRAMES = 6;          // first 4 frames are active
constexpr int ATTACK_ACTIVE = 4;
constexpr int ATTACK_COOLDOWN = 8;
constexpr int HEAVY_COOLDOWN = 12;
constexpr int COMBO_WINDOW = 12;
constexpr int PLAYER_INVULN = 30;
constexpr int ENEMY_HURT_FRAMES = 8;

// Resources
constexpr int START_HP = 5;
constexpr int MAX_ENERGY = 6;
constexpr int HEAL_COST = 3;
constexpr int KNIFE_COST = 1;
constexpr float KNIFE_SPEED = 30.0f;
constexpr int KNIFE_LIFE = 24;

}  // namespace tune
