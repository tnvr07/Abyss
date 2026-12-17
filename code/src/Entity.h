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
    Default,
    // world
    Wall, Floor, Door, Column, Machine, MachineFill, DebrisOrange, DebrisPurple, Spike, Veil,
    Water, Fungus, Crystal, Seal, Daylight,
    // highlighted cells (dark symbol on a coloured background)
    Checkpoint, DashOrb, JumpOrb,
    Heart,
    // creatures and effects
    Player, PlayerHurt, Energy, Enemy, Bat, Boss, BossAlert, Slash, Knife,
    // interface
    Hud, HudDim, Title, Warn
};

// Shared base for everything that moves: Player, Enemy (and its subclasses), Projectile.
// Its data is protected: other classes read it through getters and change it only
// through the small set of methods below.
class Entity {
public:
    virtual ~Entity() = default;

    // ---- Position and size
    float x() const { return x_; }
    float y() const { return y_; }
    float width() const { return w_; }
    float height() const { return h_; }
    float centerX() const { return x_ + w_ * 0.5f; }
    float centerY() const { return y_ + h_ * 0.5f; }
    Rect box() const { return {x_, y_, w_, h_}; }
    void setPosition(float x, float y) {
        x_ = x;
        y_ = y;
    }

    // ---- Motion
    float vx() const { return vx_; }
    float vy() const { return vy_; }
    void setVelocity(float vx, float vy) {
        vx_ = vx;
        vy_ = vy;
    }
    int facing() const { return facing_; }
    void setFacing(int dir) { facing_ = dir < 0 ? -1 : 1; }

    // ---- Health
    int hp() const { return hp_; }
    int maxHp() const { return maxHp_; }
    bool isAlive() const { return alive_; }

    // ---- Contract with CollisionSystem: it reads these rules...
    bool feelsGravity() const { return usesGravity_ && !gravityPaused_; }
    bool passesBarriers() const { return passesBarriers_; }
    bool canLeaveRoom() const { return canLeaveRoom_; }
    // ...and reports what the entity touched during the last step.
    bool onGround() const { return onGround_; }
    bool hitWall() const { return hitWall_; }
    void setContacts(bool ground, bool wall) {
        onGround_ = ground;
        hitWall_ = wall;
    }

    // ---- Drawing: one string per row (spaces are transparent) and a colour.
    virtual std::vector<std::string> sprite() const = 0;
    virtual Color color() const = 0;

protected:
    void loseHealth(int amount) {
        hp_ -= amount;
        if (hp_ <= 0) {
            hp_ = 0;
            alive_ = false;
        }
    }

    float x_ = 0, y_ = 0;
    float vx_ = 0, vy_ = 0;
    float w_ = 1, h_ = 1;
    int hp_ = 1, maxHp_ = 1;
    int facing_ = 1;            // -1 left, +1 right
    bool alive_ = true;

    bool onGround_ = false;
    bool hitWall_ = false;
    bool usesGravity_ = true;
    bool gravityPaused_ = false;
    bool passesBarriers_ = false;  // can move through energy veils
    bool canLeaveRoom_ = false;    // open room edges are exits, not walls
};
