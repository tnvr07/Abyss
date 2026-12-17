#include "CombatSystem.h"

#include <algorithm>

CombatSystem::Result CombatSystem::resolve(Player& player,
                                           std::vector<std::unique_ptr<Enemy>>& enemies,
                                           std::vector<Projectile>& projectiles) const {
    Result result;

    // The player's sword. A down strike that lands bounces the player up.
    if (player.attackActive()) {
        Rect hitbox = player.attackBox();
        for (auto& e : enemies) {
            if (!e->isAlive() || !overlaps(hitbox, e->box())) continue;
            if (e->takeHit(player.attackDamage(), player.centerX()) && player.isDownAttack()) player.bounce();
        }
    }

    // Thrown knives break on the first enemy they hit.
    for (auto& p : projectiles) {
        if (!p.isAlive()) continue;
        for (auto& e : enemies) {
            if (e->isAlive() && overlaps(p.box(), e->box()) &&
                e->takeHit(p.damage(), p.centerX() - p.facing())) {
                p.expire();
                break;
            }
        }
    }

    // Touching an enemy hurts.
    Rect body = shrink(player.box(), 0.1f);
    for (auto& e : enemies) {
        if (e->isAlive() && overlaps(body, shrink(e->box(), 0.1f))) player.takeHit(e->contactDamage(), e->centerX());
    }

    // Defeated enemies fill the energy meter; the boss ends the game.
    for (auto& e : enemies) {
        if (e->isAlive()) continue;
        if (e->isBoss()) result.bossDefeated = true;
        else player.gainEnergy(e->energyReward());
    }
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const auto& e) { return !e->isAlive(); }),
                  enemies.end());
    projectiles.erase(std::remove_if(projectiles.begin(), projectiles.end(),
                                     [](const Projectile& p) { return !p.isAlive(); }),
                      projectiles.end());
    return result;
}
