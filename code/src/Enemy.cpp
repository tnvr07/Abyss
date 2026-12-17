#include "Enemy.h"

#include <algorithm>
#include <cmath>

#include "Tuning.h"

// ---------------------------------------------------------------- Enemy

void Enemy::tick() {
    if (hurtTimer > 0) --hurtTimer;
    if (knockTimer > 0) --knockTimer;
}

bool Enemy::takeHit(int damage, float fromX) {
    if (hurtTimer > 0 || !alive) return false;
    hp -= damage;
    hurtTimer = tune::ENEMY_HURT_FRAMES;
    if (!knockbackImmune) {
        knockTimer = 6;
        vx = (centerX() < fromX ? -1.0f : 1.0f) * 9.0f;
        vy = usesGravity ? -7.0f : 0.0f;
    }
    if (hp <= 0) alive = false;
    return true;
}

// ---------------------------------------------------------------- PatrolEnemy

PatrolEnemy::PatrolEnemy() {
    name = "Husk";
    hp = maxHp = 2;
    energyReward = 2;
}

void PatrolEnemy::think(const Player&, const Room& room, const CollisionSystem& physics) {
    if (knockTimer > 0) return;
    if (hitWall || (onGround && !physics.groundAhead(*this, room, facing))) facing = -facing;
    vx = facing * 4.0f;
}

std::vector<std::string> PatrolEnemy::sprite() const { return {"g"}; }
Color PatrolEnemy::color() const { return flash(Color::Enemy); }

// ---------------------------------------------------------------- ChaserEnemy

ChaserEnemy::ChaserEnemy() {
    name = "Shade";
    hp = maxHp = 1;
    usesGravity = false;
    energyReward = 1;
}

void ChaserEnemy::think(const Player& player, const Room&, const CollisionSystem&) {
    ++t_;
    if (knockTimer > 0) return;
    float dx = player.centerX() - centerX();
    float dy = player.centerY() - centerY();
    float dist = std::sqrt(dx * dx + dy * dy);
    if (player.alive && dist < 11.0f && dist > 0.01f) {
        vx = dx / dist * 6.5f;
        vy = dy / dist * 6.5f;
        facing = dx < 0 ? -1 : 1;
    } else {
        vx = 0;
        vy = std::sin(t_ * 0.15f) * 1.5f;   // idle hover
    }
}

std::vector<std::string> ChaserEnemy::sprite() const { return {(t_ / 4) % 2 ? "v" : "V"}; }
Color ChaserEnemy::color() const { return flash(Color::Bat); }

// ---------------------------------------------------------------- Boss

Boss::Boss() {
    name = "The Warden";
    w = 3;
    h = 2;
    hp = maxHp = 16;
    knockbackImmune = true;
    energyReward = 0;
}

void Boss::think(const Player& player, const Room&, const CollisionSystem&) {
    float dx = player.centerX() - centerX();
    int toward = dx < 0 ? -1 : 1;

    switch (state_) {
        case State::Dormant:
            vx = 0;
            // Wakes when the player drops into the arena.
            if (player.x > 9.5f && player.y > 10.5f) {
                state_ = State::Idle;
                timer_ = 30;
            }
            break;

        case State::Idle:
            vx = 0;
            facing = toward;
            if (--timer_ <= 0) {
                ++pattern_;
                if (pattern_ % 3 == 0) {          // every third move is a leap
                    state_ = State::Leap;
                    vy = -24.0f;
                    vx = std::clamp(dx / 0.8f, -14.0f, 14.0f);
                    airFrames_ = 0;
                } else {
                    state_ = State::Windup;       // flashes before charging: the tell
                    timer_ = enraged() ? 10 : 16;
                }
            }
            break;

        case State::Windup:
            vx = 0;
            facing = toward;
            if (--timer_ <= 0) state_ = State::Charge;
            break;

        case State::Charge:
            vx = facing * (enraged() ? 21.0f : 16.0f);
            if (hitWall) {                       // slammed into the wall: open to punishment
                state_ = State::Stunned;
                timer_ = enraged() ? 20 : 32;
                vx = 0;
            }
            break;

        case State::Stunned:
            vx = 0;
            if (--timer_ <= 0) {
                state_ = State::Idle;
                timer_ = enraged() ? 14 : 28;
            }
            break;

        case State::Leap:
            ++airFrames_;
            if (airFrames_ > 4 && onGround) {
                state_ = State::Idle;
                timer_ = enraged() ? 14 : 26;
                vx = 0;
            }
            break;
    }
}

std::vector<std::string> Boss::sprite() const {
    switch (state_) {
        case State::Dormant: return {"{-}", "/ \\"};
        case State::Stunned: return {"{x}", "/ \\"};
        case State::Charge: return facing > 0 ? std::vector<std::string>{"{O>", "/ \\"}
                                              : std::vector<std::string>{"<O}", "/ \\"};
        default: return {"{O}", "/ \\"};
    }
}

Color Boss::color() const {
    if (hurtTimer > 0) return Color::Slash;
    if (state_ == State::Windup && (timer_ / 2) % 2 == 0) return Color::BossAlert;
    return Color::Boss;
}
