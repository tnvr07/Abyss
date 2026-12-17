#include "Player.h"

#include <algorithm>

#include "Tuning.h"

Player::Player() {
    w = 1;
    h = 1;
    hp = maxHp = tune::START_HP;
    canLeaveRoom = true;
}

void Player::steer(int dir) {
    // A repeat of the same key while still moving keeps the hold short;
    // a fresh press holds longer to bridge the terminal's key-repeat delay.
    moveHold = (moveDir == dir && moveHold > 0) ? tune::MOVE_HOLD_REPEAT : tune::MOVE_HOLD_FIRST;
    moveDir = dir;
    if (!dashing()) facing = dir;
}

void Player::applyInput(const FrameInput& in) {
    if (in.left) steer(-1);
    if (in.right) steer(+1);
    if (in.down) {
        moveHold = 0;                      // S stops you dead...
        downAim = tune::DOWN_AIM_FRAMES;   // ...and aims the next air attack downward
    }

    if (onGround) {
        coyote = tune::COYOTE_FRAMES;
        airJumps = hasDoubleJump ? 1 : 0;
        airDashUsed = false;
    }

    if (in.jump && !dashing()) {
        if (onGround || coyote > 0) {
            vy = -tune::JUMP_SPEED;
            coyote = 0;
        } else if (airJumps > 0) {
            vy = -tune::JUMP_SPEED;
            --airJumps;
        }
    }

    if (in.dash && hasDash && dashCooldown == 0 && !dashing() && (onGround || !airDashUsed)) {
        dashTimer = tune::DASH_FRAMES;
        dashCooldown = tune::DASH_COOLDOWN;
        if (!onGround) airDashUsed = true;
    }

    if (in.attack && attackCooldown == 0 && !dashing()) {
        downAttack = !onGround && downAim > 0;
        combo = (comboWindow > 0 && !downAttack) ? combo + 1 : 1;
        heavy = combo == 3;                 // third hit of a combo is a heavy strike
        attackTimer = tune::ATTACK_FRAMES;
        attackCooldown = heavy ? tune::HEAVY_COOLDOWN : tune::ATTACK_COOLDOWN;
        comboWindow = 0;
    }

    gravityPaused = dashing();
    passesBarriers = dashing();
    if (dashing()) {
        vx = facing * tune::DASH_SPEED;
        vy = 0;
    } else if (knockTimer == 0) {
        vx = moveHold > 0 ? moveDir * tune::RUN_SPEED : 0.0f;
    }
}

void Player::tickTimers(bool insideVeil) {
    if (moveHold > 0) --moveHold;
    if (downAim > 0) --downAim;
    if (coyote > 0 && !onGround) --coyote;
    if (dashTimer > 0 && !(dashTimer == 1 && insideVeil)) --dashTimer;
    if (dashCooldown > 0) --dashCooldown;
    if (attackTimer > 0) {
        if (--attackTimer == 0) {
            comboWindow = heavy ? 0 : tune::COMBO_WINDOW;
            if (heavy) combo = 0;
        }
    } else if (comboWindow > 0) {
        --comboWindow;
    }
    if (attackCooldown > 0) --attackCooldown;
    if (invuln > 0) --invuln;
    if (knockTimer > 0) --knockTimer;
}

bool Player::attackActive() const {
    return attackTimer > tune::ATTACK_FRAMES - tune::ATTACK_ACTIVE;
}

Rect Player::attackBox() const {
    if (downAttack) return {x - 0.5f, y + h, w + 1.0f, 1.6f};
    float reach = heavy ? 2.6f : 2.0f;
    return facing > 0 ? Rect{x + w, y - 0.3f, reach, h + 0.6f}
                      : Rect{x - reach, y - 0.3f, reach, h + 0.6f};
}

void Player::bounce() {
    vy = -tune::BOUNCE_SPEED;
    airJumps = hasDoubleJump ? 1 : 0;
    airDashUsed = false;
    attackTimer = std::min(attackTimer, tune::ATTACK_FRAMES - tune::ATTACK_ACTIVE);  // one bounce per swing
}

bool Player::hurt(int damage, float fromX) {
    if (invuln > 0 || dashing() || !alive) return false;
    hp -= damage;
    invuln = tune::PLAYER_INVULN;
    knockTimer = 8;
    vx = (centerX() < fromX ? -1.0f : 1.0f) * 10.0f;
    vy = -12.0f;
    moveHold = 0;
    return true;
}

void Player::resetMotion() {
    vx = vy = 0;
    moveHold = 0;
    dashTimer = 0;
    knockTimer = 0;
    attackTimer = 0;
    gravityPaused = passesBarriers = false;
}

std::vector<std::string> Player::sprite() const { return {"@"}; }

Color Player::color() const {
    if (invuln > 0 && (invuln / 3) % 2 == 0) return Color::PlayerHurt;
    if (dashing()) return Color::DashOrb;
    return Color::Player;
}
