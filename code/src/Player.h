#pragma once

#include "Entity.h"
#include "InputHandler.h"

// Holds health, energy, abilities and the player's move/attack state.
class Player : public Entity {
public:
    Player();

    // Step 2 of the game loop: turn this frame's input into intentions and velocity.
    void applyInput(const FrameInput& in);
    // End of frame: count down timers. A dash that would end inside a veil is extended.
    void tickTimers(bool insideVeil);

    bool dashing() const { return dashTimer > 0; }
    bool attackActive() const;
    Rect attackBox() const;
    void bounce();                              // pogo off an enemy or spikes
    bool hurt(int damage, float fromX);         // false while invulnerable or dashing
    void resetMotion();

    std::vector<std::string> sprite() const override;
    Color color() const override;

    // Abilities and resources
    bool hasDash = false;
    bool hasDoubleJump = false;
    int energy = 0;

    // Combat state
    bool downAttack = false;
    bool heavy = false;
    int attackTimer = 0;
    int invuln = 0;

    // Last place the player stood safely (spikes send you back here)
    float safeX = 0, safeY = 0;

private:
    void steer(int dir);

    int moveDir = 0, moveHold = 0, downAim = 0;
    int coyote = 0, airJumps = 0;
    bool airDashUsed = false;
    int dashTimer = 0, dashCooldown = 0;
    int attackCooldown = 0, combo = 0, comboWindow = 0;
    int knockTimer = 0;
};
