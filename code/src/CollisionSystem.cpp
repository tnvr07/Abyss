#include "CollisionSystem.h"

#include <algorithm>
#include <cmath>

#include "Tuning.h"

namespace {
constexpr float EPS = 0.001f;
constexpr float MAX_SUBSTEP = 0.45f;

int tileOf(float v) { return static_cast<int>(std::floor(v)); }
}  // namespace

bool CollisionSystem::solidFor(const Entity& e, const Room& room, int tx, int ty) const {
    if (ty < 0 || ty >= room.height()) return true;               // floor and ceiling of the world
    if (tx < 0 || tx >= room.width()) return !e.canLeaveRoom();   // open edges are exits for the player
    char c = room.at(tx, ty);
    if (tiles::isSolid(c)) return true;
    if (c == tiles::Veil) return !e.passesBarriers();
    return false;
}

bool CollisionSystem::blockedAt(const Entity& e, const Room& room, float nx, float ny) const {
    int x0 = tileOf(nx), x1 = tileOf(nx + e.width() - EPS);
    int y0 = tileOf(ny), y1 = tileOf(ny + e.height() - EPS);
    for (int ty = y0; ty <= y1; ++ty)
        for (int tx = x0; tx <= x1; ++tx)
            if (solidFor(e, room, tx, ty)) return true;
    return false;
}

void CollisionSystem::step(Entity& e, const Room& room, float dt) const {
    Motion m{e.x(), e.y(), e.vx(), e.vy()};

    if (e.feelsGravity()) m.vy = std::min(m.vy + tune::GRAVITY * dt, tune::MAX_FALL);

    float dx = m.vx * dt;
    float dy = m.vy * dt;
    int steps = std::max(1, static_cast<int>(std::ceil(std::max(std::fabs(dx), std::fabs(dy)) / MAX_SUBSTEP)));
    for (int i = 0; i < steps; ++i) {
        moveX(e, room, m, dx / steps);
        moveY(e, room, m, dy / steps);
    }

    e.setPosition(m.x, m.y);
    e.setVelocity(m.vx, m.vy);
    e.setContacts(m.ground, m.wall);
}

void CollisionSystem::moveX(const Entity& e, const Room& room, Motion& m, float dx) const {
    if (dx == 0.0f) return;
    float nx = m.x + dx;
    if (!blockedAt(e, room, nx, m.y)) {
        m.x = nx;
        return;
    }
    // Slide flush against the wall we bumped into.
    float snapped = dx > 0 ? std::floor(nx + e.width() - EPS) - e.width() : std::floor(nx) + 1.0f;
    bool forward = dx > 0 ? snapped >= m.x - EPS : snapped <= m.x + EPS;
    if (forward && !blockedAt(e, room, snapped, m.y)) m.x = snapped;
    m.vx = 0;
    m.wall = true;
}

void CollisionSystem::moveY(const Entity& e, const Room& room, Motion& m, float dy) const {
    if (dy == 0.0f) return;
    float ny = m.y + dy;
    if (!blockedAt(e, room, m.x, ny)) {
        m.y = ny;
        return;
    }
    float snapped = dy > 0 ? std::floor(ny + e.height() - EPS) - e.height() : std::floor(ny) + 1.0f;
    bool forward = dy > 0 ? snapped >= m.y - EPS : snapped <= m.y + EPS;
    if (forward && !blockedAt(e, room, m.x, snapped)) m.y = snapped;
    if (dy > 0) m.ground = true;
    m.vy = 0;
}

bool CollisionSystem::touchesTile(const Rect& r, const Room& room, char tile, int* outX, int* outY) const {
    int x0 = tileOf(r.x), x1 = tileOf(r.x + r.w - EPS);
    int y0 = tileOf(r.y), y1 = tileOf(r.y + r.h - EPS);
    for (int ty = y0; ty <= y1; ++ty) {
        for (int tx = x0; tx <= x1; ++tx) {
            if (room.inside(tx, ty) && room.at(tx, ty) == tile) {
                if (outX) *outX = tx;
                if (outY) *outY = ty;
                return true;
            }
        }
    }
    return false;
}

bool CollisionSystem::groundAhead(const Entity& e, const Room& room, int dir) const {
    // Look one frame of movement ahead so the walker turns before it steps over the edge.
    float look = 0.05f + std::fabs(e.vx()) * tune::DT;
    float frontX = dir > 0 ? e.x() + e.width() + look : e.x() - look;
    int tx = tileOf(frontX);
    int feetRow = tileOf(e.y() + e.height() - EPS);
    if (room.at(tx, feetRow) == tiles::Spike) return false;   // walkers avoid spikes
    return solidFor(e, room, tx, feetRow + 1);
}
