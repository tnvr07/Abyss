#pragma once

#include "Entity.h"
#include "Room.h"

// Applies gravity, moves entities and resolves collisions against the tile grid.
// Movement is split into small sub-steps so fast objects (dash, falling) never
// tunnel through a one-tile wall.
class CollisionSystem {
public:
    void step(Entity& e, const Room& room, float dt) const;

    bool solidFor(const Entity& e, const Room& room, int tx, int ty) const;
    bool blockedAt(const Entity& e, const Room& room, float nx, float ny) const;

    // True if any tile overlapped by r is `tile`; optionally returns its position.
    bool touchesTile(const Rect& r, const Room& room, char tile,
                     int* outX = nullptr, int* outY = nullptr) const;

    // For walking enemies: is there safe floor one step ahead in `dir`?
    bool groundAhead(const Entity& e, const Room& room, int dir) const;

private:
    void moveX(Entity& e, const Room& room, float dx) const;
    void moveY(Entity& e, const Room& room, float dy) const;
};
