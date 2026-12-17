#pragma once

#include <string>
#include <vector>

// Axis-aligned box in tile units. y grows downward, like terminal rows.
struct Rect {
    float x, y, w, h;
};

inline bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

inline Rect shrink(const Rect& r, float by) {
    return {r.x + by, r.y + by, r.w - 2 * by, r.h - 2 * by};
}

// Logical colours. Renderer maps them to the terminal's palette.
enum class Color {
    Default, Wall, Platform, Player, PlayerHurt, Enemy, Bat, Boss, BossAlert,
    Spike, Veil, Checkpoint, Heart, DashOrb, JumpOrb, Hud, HudDim, Slash, Knife,
    Title, Warn
};

// Shared base for everything that moves: Player, Enemy and its subclasses.
class Entity {
public:
    virtual ~Entity() = default;

    float x = 0, y = 0;     // top-left corner
    float vx = 0, vy = 0;
    float w = 1, h = 1;
    int hp = 1, maxHp = 1;
    int facing = 1;         // -1 left, +1 right
    bool alive = true;

    // Written by CollisionSystem every step
    bool onGround = false;
    bool hitWall = false;

    // Read by CollisionSystem
    bool usesGravity = true;
    bool gravityPaused = false;
    bool passesBarriers = false;  // can move through energy veils
    bool canLeaveRoom = false;    // open room edges are exits, not walls

    Rect box() const { return {x, y, w, h}; }
    float centerX() const { return x + w * 0.5f; }
    float centerY() const { return y + h * 0.5f; }

    // One string per row; spaces are transparent.
    virtual std::vector<std::string> sprite() const = 0;
    virtual Color color() const = 0;
};
