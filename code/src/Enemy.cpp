#include "Enemy.h"

#include <algorithm>
#include <cmath>

#include "Tuning.h"

// ---------------------------------------------------------------- Enemy

void Enemy::tick() {
    if (hurtTimer_ > 0) --hurtTimer_;
    if (knockTimer_ > 0) --knockTimer_;
}

bool Enemy::takeHit(int damage, float fromX) {
    if (hurtTimer_ > 0 || !alive_) return false;
    loseHealth(damage);
    hurtTimer_ = tune::ENEMY_HURT_FRAMES;
    if (!knockbackImmune_) {
        knockTimer_ = 6;
        vx_ = (centerX() < fromX ? -1.0f : 1.0f) * 9.0f;
        vy_ = usesGravity_ ? -7.0f : 0.0f;
    }
    return true;
}

// ---------------------------------------------------------------- PatrolEnemy

PatrolEnemy::PatrolEnemy() {
    name_ = "Husk";
    hp_ = maxHp_ = 2;
    energyReward_ = 2;
}

void PatrolEnemy::think(const Player&, const Room& room, const CollisionSystem& physics) {
    if (knockTimer_ > 0) return;
    if (hitWall_ || (onGround_ && !physics.groundAhead(*this, room, facing_))) facing_ = -facing_;
    vx_ = facing_ * 4.0f;
}

std::vector<std::string> PatrolEnemy::sprite() const { return {"g"}; }
Color PatrolEnemy::color() const { return flash(Color::Enemy); }

// ---------------------------------------------------------------- ChaserEnemy

ChaserEnemy::ChaserEnemy() {
    name_ = "Shade";
    hp_ = maxHp_ = 1;
    usesGravity_ = false;
    energyReward_ = 1;
}

void ChaserEnemy::think(const Player& player, const Room&, const CollisionSystem&) {
    ++t_;
    if (knockTimer_ > 0) return;
    float dx = player.centerX() - centerX();
    float dy = player.centerY() - centerY();
    float dist = std::sqrt(dx * dx + dy * dy);
    if (player.isAlive() && dist < 11.0f && dist > 0.01f) {
        vx_ = dx / dist * 6.5f;
        vy_ = dy / dist * 6.5f;
        facing_ = dx < 0 ? -1 : 1;
    } else {
        vx_ = 0;
        vy_ = std::sin(t_ * 0.15f) * 1.5f;   // idle hover
    }
}

std::vector<std::string> ChaserEnemy::sprite() const { return {(t_ / 4) % 2 ? "v" : "V"}; }
Color ChaserEnemy::color() const { return flash(Color::Bat); }

// ---------------------------------------------------------------- Boss

Boss::Boss() {
    name_ = "The Warden";
    w_ = 3;
    h_ = 2;
    hp_ = maxHp_ = 16;
    knockbackImmune_ = true;
    energyReward_ = 0;
}

std::string Boss::healthBarLabel() const { return name_ + (enraged() ? " (enraged)" : ""); }

void Boss::think(const Player& player, const Room&, const CollisionSystem&) {
    float dx = player.centerX() - centerX();
    int toward = dx < 0 ? -1 : 1;

    switch (state_) {
        case State::Dormant:
            vx_ = 0;
            // Wakes when the player comes down to its level of the arena.
            if (std::fabs(dx) < 26.0f && std::fabs(player.centerY() - centerY()) < 4.0f) {
                state_ = State::Idle;
                timer_ = 30;
            }
            break;

        case State::Idle:
            vx_ = 0;
            facing_ = toward;
            if (--timer_ <= 0) {
                ++pattern_;
                if (pattern_ % 3 == 0) {          // every third move is a leap
                    state_ = State::Leap;
                    vy_ = -24.0f;
                    vx_ = std::clamp(dx / 0.8f, -14.0f, 14.0f);
                    airFrames_ = 0;
                } else {
                    state_ = State::Windup;       // flashes before charging: the tell
                    timer_ = enraged() ? 10 : 16;
                }
            }
            break;

        case State::Windup:
            vx_ = 0;
            facing_ = toward;
            if (--timer_ <= 0) state_ = State::Charge;
            break;

        case State::Charge:
            vx_ = facing_ * (enraged() ? 21.0f : 16.0f);
            if (hitWall_) {                      // slammed into the wall: open to punishment
                state_ = State::Stunned;
                timer_ = enraged() ? 20 : 32;
                vx_ = 0;
            }
            break;

        case State::Stunned:
            vx_ = 0;
            if (--timer_ <= 0) {
                state_ = State::Idle;
                timer_ = enraged() ? 14 : 28;
            }
            break;

        case State::Leap:
            ++airFrames_;
            if (airFrames_ > 4 && onGround_) {
                state_ = State::Idle;
                timer_ = enraged() ? 14 : 26;
                vx_ = 0;
            }
            break;
    }
}

std::vector<std::string> Boss::sprite() const {
    switch (state_) {
        case State::Dormant: return {"{-}", "/ \\"};
        case State::Stunned: return {"{x}", "/ \\"};
        case State::Charge: return facing_ > 0 ? std::vector<std::string>{"{O>", "/ \\"}
                                               : std::vector<std::string>{"<O}", "/ \\"};
        default: return {"{O}", "/ \\"};
    }
}

Color Boss::color() const {
    if (hurtTimer_ > 0) return Color::Slash;
    if (state_ == State::Windup && (timer_ / 2) % 2 == 0) return Color::BossAlert;
    return Color::Boss;
}
