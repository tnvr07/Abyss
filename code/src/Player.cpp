#include "Player.h"

#include <algorithm>

#include "Tuning.h"

Player::Player() {
    w_ = 1;
    h_ = 1;
    hp_ = maxHp_ = tune::START_HP;
    canLeaveRoom_ = true;
}

// ------------------------------------------------------------------ game loop

void Player::steer(int dir) {
    // A repeat of the same key while still moving keeps the hold short;
    // a fresh press holds longer to bridge the terminal's key-repeat delay.
    moveHold_ = (moveDir_ == dir && moveHold_ > 0) ? tune::MOVE_HOLD_REPEAT : tune::MOVE_HOLD_FIRST;
    moveDir_ = dir;
    if (!dashing()) facing_ = dir;
}

void Player::applyInput(const FrameInput& in) {
    if (in.left) steer(-1);
    if (in.right) steer(+1);
    if (in.down) {
        moveHold_ = 0;                      // S stops you dead...
        downAim_ = tune::DOWN_AIM_FRAMES;   // ...and aims the next air attack downward
    }

    if (onGround_) {
        coyote_ = tune::COYOTE_FRAMES;
        airJumps_ = hasDoubleJump_ ? 1 : 0;
        airDashUsed_ = false;
    }

    if (in.jump && !dashing()) {
        if (onGround_ || coyote_ > 0) {
            vy_ = -tune::JUMP_SPEED;
            coyote_ = 0;
        } else if (airJumps_ > 0) {
            vy_ = -tune::JUMP_SPEED;
            --airJumps_;
        }
    }

    if (in.dash && hasDash_ && dashCooldown_ == 0 && !dashing() && (onGround_ || !airDashUsed_)) {
        dashTimer_ = tune::DASH_FRAMES;
        dashCooldown_ = tune::DASH_COOLDOWN;
        if (!onGround_) airDashUsed_ = true;
    }

    if (in.attack && attackCooldown_ == 0 && !dashing()) {
        downAttack_ = !onGround_ && downAim_ > 0;
        combo_ = (comboWindow_ > 0 && !downAttack_) ? combo_ + 1 : 1;
        heavy_ = combo_ == 3;                 // third hit of a combo is a heavy strike
        attackTimer_ = tune::ATTACK_FRAMES;
        attackCooldown_ = heavy_ ? tune::HEAVY_COOLDOWN : tune::ATTACK_COOLDOWN;
        comboWindow_ = 0;
    }

    gravityPaused_ = dashing();
    passesBarriers_ = dashing();
    if (dashing()) {
        vx_ = facing_ * tune::DASH_SPEED;
        vy_ = 0;
    } else if (knockTimer_ == 0) {
        vx_ = moveHold_ > 0 ? moveDir_ * tune::RUN_SPEED : 0.0f;
    }
}

void Player::tickTimers(bool insideVeil) {
    if (moveHold_ > 0) --moveHold_;
    if (downAim_ > 0) --downAim_;
    if (coyote_ > 0 && !onGround_) --coyote_;
    if (dashTimer_ > 0 && !(dashTimer_ == 1 && insideVeil)) --dashTimer_;
    if (dashCooldown_ > 0) --dashCooldown_;
    if (attackTimer_ > 0) {
        if (--attackTimer_ == 0) {
            comboWindow_ = heavy_ ? 0 : tune::COMBO_WINDOW;
            if (heavy_) combo_ = 0;
        }
    } else if (comboWindow_ > 0) {
        --comboWindow_;
    }
    if (attackCooldown_ > 0) --attackCooldown_;
    if (invuln_ > 0) --invuln_;
    if (knockTimer_ > 0) --knockTimer_;
}

// ------------------------------------------------------------------ placement

void Player::resetMotion() {
    vx_ = vy_ = 0;
    moveHold_ = 0;
    dashTimer_ = 0;
    knockTimer_ = 0;
    attackTimer_ = 0;
    gravityPaused_ = passesBarriers_ = false;
}

void Player::placeAt(float x, float y) {
    setPosition(x, y);
    safeX_ = x;
    safeY_ = y;
    resetMotion();
}

void Player::respawnAt(float x, float y) {
    placeAt(x, y);
    hp_ = maxHp_;
    alive_ = true;
    invuln_ = tune::PLAYER_INVULN;
}

void Player::rememberSafeSpot() {
    safeX_ = x_;
    safeY_ = y_;
}

void Player::returnToSafeSpot() {
    setPosition(safeX_, safeY_);
    resetMotion();
}

// ------------------------------------------------------------------ combat

bool Player::attackActive() const {
    return attackTimer_ > tune::ATTACK_FRAMES - tune::ATTACK_ACTIVE;
}

Rect Player::attackBox() const {
    if (downAttack_) return {x_ - 0.5f, y_ + h_, w_ + 1.0f, 1.6f};
    float reach = heavy_ ? 2.6f : 2.0f;
    return facing_ > 0 ? Rect{x_ + w_, y_ - 0.3f, reach, h_ + 0.6f}
                       : Rect{x_ - reach, y_ - 0.3f, reach, h_ + 0.6f};
}

void Player::bounce() {
    vy_ = -tune::BOUNCE_SPEED;
    airJumps_ = hasDoubleJump_ ? 1 : 0;
    airDashUsed_ = false;
    attackTimer_ = std::min(attackTimer_, tune::ATTACK_FRAMES - tune::ATTACK_ACTIVE);  // one bounce per swing
}

bool Player::takeHit(int damage, float fromX) {
    if (invuln_ > 0 || dashing() || !alive_) return false;
    loseHealth(damage);
    invuln_ = tune::PLAYER_INVULN;
    knockTimer_ = 8;
    vx_ = (centerX() < fromX ? -1.0f : 1.0f) * 10.0f;
    vy_ = -12.0f;
    moveHold_ = 0;
    return true;
}

bool Player::touchSpikes() {
    if (dashing()) return false;     // a dash skims over them
    bool hurt = false;
    if (invuln_ == 0) {
        loseHealth(1);
        invuln_ = tune::PLAYER_INVULN;
        hurt = true;
    }
    returnToSafeSpot();
    return hurt;
}

// ------------------------------------------------------------------ resources

int Player::maxEnergy() const { return tune::MAX_ENERGY; }

void Player::gainEnergy(int amount) { energy_ = std::min(tune::MAX_ENERGY, energy_ + amount); }

std::optional<Projectile> Player::throwKnife() {
    if (energy_ < tune::KNIFE_COST) return std::nullopt;
    energy_ -= tune::KNIFE_COST;
    return Projectile(centerX() + facing_ * 0.6f, centerY(), facing_);
}

Player::HealResult Player::tryHeal() {
    if (hp_ >= maxHp_) return HealResult::AlreadyFull;
    if (energy_ < tune::HEAL_COST) return HealResult::NotEnoughEnergy;
    energy_ -= tune::HEAL_COST;
    hp_ += 1;
    return HealResult::Healed;
}

void Player::setMaxHp(int value) {
    maxHp_ = std::max(1, value);
    hp_ = std::min(hp_, maxHp_);
}

void Player::addHeartVessel() {
    maxHp_ += 1;
    hp_ = maxHp_;
}

// ------------------------------------------------------------------ drawing

std::vector<std::string> Player::sprite() const {
    const auto& hero = character();
    return std::vector<std::string>(hero.rows, hero.rows + hero.height);
}

Color Player::color() const {
    if (invuln_ > 0 && (invuln_ / 3) % 2 == 0) return Color::PlayerHurt;
    if (dashing()) return Color::Energy;
    return Color::Player;
}
