#pragma once

#include "Entity.h"

// A thrown knife. It flies straight, ignores gravity, and breaks on the first
// wall, veil or enemy it meets, or after a short time.
class Projectile : public Entity {
public:
    Projectile(float centerX, float centerY, int dir);

    void update();          // call after the physics step
    void expire() { alive_ = false; }
    int damage() const { return 1; }

    std::vector<std::string> sprite() const override;
    Color color() const override { return Color::Knife; }

private:
    int life_;
};
