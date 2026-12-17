#pragma once

#include "CollisionSystem.h"
#include "Entity.h"
#include "Player.h"
#include "Room.h"

// Base class for every hostile creature. Subclasses override think() to set
// their velocity each frame; CollisionSystem then moves them like any entity.
class Enemy : public Entity {
public:
    virtual void think(const Player& player, const Room& room, const CollisionSystem& physics) = 0;
    virtual void tick();
    virtual bool isBoss() const { return false; }

    // Returns true if the hit landed (enemies flash briefly and can't be hit twice by one swing).
    bool takeHit(int damage, float fromX);

    std::string name;
    int contactDamage = 1;
    int energyReward = 1;

protected:
    int hurtTimer = 0;
    int knockTimer = 0;
    bool knockbackImmune = false;
    Color flash(Color normal) const { return hurtTimer > 0 ? Color::Slash : normal; }
};

// Walks back and forth, turning at walls, ledges and spikes.
class PatrolEnemy : public Enemy {
public:
    PatrolEnemy();
    void think(const Player& player, const Room& room, const CollisionSystem& physics) override;
    std::vector<std::string> sprite() const override;
    Color color() const override;
};

// A flying shade: drifts in place, then swoops straight at the player when close.
class ChaserEnemy : public Enemy {
public:
    ChaserEnemy();
    void think(const Player& player, const Room& room, const CollisionSystem& physics) override;
    std::vector<std::string> sprite() const override;
    Color color() const override;

private:
    int t_ = 0;
};

// The Warden: a multi-pattern boss that alternates a telegraphed charge with a leap.
// Below half health it gets faster and rests less.
class Boss : public Enemy {
public:
    Boss();
    void think(const Player& player, const Room& room, const CollisionSystem& physics) override;
    bool isBoss() const override { return true; }
    bool awake() const { return state_ != State::Dormant; }
    bool enraged() const { return hp <= maxHp / 2; }
    std::vector<std::string> sprite() const override;
    Color color() const override;

private:
    enum class State { Dormant, Idle, Windup, Charge, Stunned, Leap };
    State state_ = State::Dormant;
    int timer_ = 0;
    int pattern_ = 0;
    int airFrames_ = 0;
};
