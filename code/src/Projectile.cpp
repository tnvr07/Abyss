#include "Projectile.h"

#include "Tuning.h"

Projectile::Projectile(float centerX, float centerY, int dir) : life_(tune::KNIFE_LIFE) {
    w_ = 0.5f;
    h_ = 0.4f;
    x_ = centerX - w_ * 0.5f;
    y_ = centerY - h_ * 0.5f;
    facing_ = dir < 0 ? -1 : 1;
    vx_ = facing_ * tune::KNIFE_SPEED;
    usesGravity_ = false;
}

void Projectile::update() {
    if (hitWall_ || --life_ <= 0) alive_ = false;
}

std::vector<std::string> Projectile::sprite() const { return {facing_ > 0 ? ">" : "<"}; }
