#pragma once

#include <memory>
#include <vector>

#include "Enemy.h"
#include "Player.h"
#include "Projectile.h"

// Settles every fight in the room once per frame: sword hits, down-strike
// bounces, knives, and enemies touching the player. Defeated enemies fill the
// player's energy meter and are removed.
class CombatSystem {
public:
    struct Result {
        bool bossDefeated = false;
    };

    Result resolve(Player& player,
                   std::vector<std::unique_ptr<Enemy>>& enemies,
                   std::vector<Projectile>& projectiles) const;
};
