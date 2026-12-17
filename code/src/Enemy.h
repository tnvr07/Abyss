#pragma once

#include <string>

#include "CollisionSystem.h"
#include "Entity.h"
#include "Player.h"
#include "Room.h"

// Base class for every hostile creature. Subclasses override think() to choose
// their velocity each frame; CollisionSystem then moves them like any entity.
class Enemy : public Entity {
public:
    virtual void think(const Player& player, const Room& room, const CollisionSystem& physics) = 0;
    virtual void tick();

    // Returns true if the hit landed (enemies flash briefly and can't be hit twice by one swing).
    bool takeHit(int damage, float fromX);

    // Polymorphic hooks used by the rest of the game, so it never needs to
    // check which kind of enemy it is holding.
    virtual bool isBoss() const { return false; }          // defeating it wins the game
    virtual bool showsHealthBar() const { return false; }  // drawn in the HUD
    virtual std::string healthBarLabel() const { return name_; }

    const std::string& name() const { return name_; }
    int contactDamage() const { return contactDamage_; }
    int energyReward() const { return energyReward_; }

protected:
    Color flash(Color normal) const { return hurtTimer_ > 0 ? Color::Slash : normal; }

    std::string name_;
    int contactDamage_ = 1;
    int energyReward_ = 1;
    int hurtTimer_ = 0;
    int knockTimer_ = 0;
    bool knockbackImmune_ = false;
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
    bool showsHealthBar() const override { return awake(); }
    std::string healthBarLabel() const override;

    bool awake() const { return state_ != State::Dormant; }
    bool enraged() const { return hp_ <= maxHp_ / 2; }

    std::vector<std::string> sprite() const override;
    Color color() const override;

private:
    enum class State { Dormant, Idle, Windup, Charge, Stunned, Leap };
    State state_ = State::Dormant;
    int timer_ = 0;
    int pattern_ = 0;
    int airFrames_ = 0;
};
