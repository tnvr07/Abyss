#pragma once

#include <optional>

#include "Character.h"
#include "Entity.h"
#include "InputHandler.h"
#include "Projectile.h"

// Holds health, energy, abilities and the player's movement and attack state.
// All of it is private: the rest of the game asks the Player to do things
// (take a hit, spend energy, unlock an ability) instead of editing its data.
class Player : public Entity {
public:
    enum class HealResult { Healed, AlreadyFull, NotEnoughEnergy };

    Player();

    // ---- Game loop
    void applyInput(const FrameInput& in);    // step 2: intentions and velocity
    void tickTimers(bool insideVeil);         // end of frame (a dash never ends inside a veil)

    // ---- Placement
    void placeAt(float x, float y);           // entering a room
    void respawnAt(float x, float y);         // after death: full health, brief invulnerability
    void rememberSafeSpot();                  // last solid footing...
    void returnToSafeSpot();                  // ...where spikes send you back to

    // ---- Combat
    bool dashing() const { return dashTimer_ > 0; }
    bool attackActive() const;
    bool isDownAttack() const { return downAttack_; }
    bool isHeavyAttack() const { return heavy_; }
    int attackDamage() const { return heavy_ ? 2 : 1; }
    Rect attackBox() const;
    void bounce();                            // pogo off an enemy or spikes
    bool takeHit(int damage, float fromX);    // false while invulnerable or dashing
    bool touchSpikes();                       // true if it cost health

    // ---- Resources
    int energy() const { return energy_; }
    int maxEnergy() const;
    void gainEnergy(int amount);
    std::optional<Projectile> throwKnife();   // empty if there isn't enough energy
    HealResult tryHeal();
    void restoreHealth() { hp_ = maxHp_; }

    // ---- Abilities and upgrades
    bool hasDash() const { return hasDash_; }
    bool hasDoubleJump() const { return hasDoubleJump_; }
    void unlockDash() { hasDash_ = true; }
    void unlockDoubleJump() { hasDoubleJump_ = true; }
    void setMaxHp(int value);
    void addHeartVessel();                    // +1 max HP and a full heal

    void selectCharacter(int slot) { slot_ = slot >= 0 && slot < roster::count ? slot : 0; }
    int characterSlot() const { return slot_; }
    const Character& character() const { return roster::choices[slot_]; }
    std::vector<std::string> sprite() const override;
    Color color() const override;

private:
    void steer(int dir);
    void resetMotion();

    int slot_ = 0;
    bool hasDash_ = false;
    bool hasDoubleJump_ = false;
    int energy_ = 0;

    int moveDir_ = 0, moveHold_ = 0, downAim_ = 0;
    int coyote_ = 0, airJumps_ = 0;
    bool airDashUsed_ = false;
    int dashTimer_ = 0, dashCooldown_ = 0;

    bool downAttack_ = false, heavy_ = false;
    int attackTimer_ = 0, attackCooldown_ = 0, combo_ = 0, comboWindow_ = 0;
    int invuln_ = 0, knockTimer_ = 0;

    float safeX_ = 0, safeY_ = 0;
};
