// Map checker: proves every room can be played in the intended order.
//
// For each room it explores every place the player can stand, using the real
// Player and CollisionSystem. From each standing spot it tries hundreds of short
// "moves" (walk, jump, jump then steer, double jump, dash, stop with S), and
// records where they land, which exits they reach and which tiles they touch.
// Then it checks the ability gates: e.g. the Old Mine's way up must be
// unreachable WITHOUT Dash and reachable WITH it.
//
//   ctest --test-dir build --output-on-failure     (runs all checks)
//   ./build/map_test dump room2 dash               (prints where you can stand)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../src/CollisionSystem.h"
#include "../src/Player.h"
#include "../src/Room.h"
#include "../src/Tuning.h"

namespace {

struct Abilities {
    bool dash = false;
    bool doubleJump = false;
};

enum Side { Left, Right, Up, Down };

struct Exploration {
    std::set<std::pair<int, int>> stands;
    std::set<std::pair<int, int>> touched;   // special tiles touched on the way
    bool exits[4] = {false, false, false, false};

    bool touchedTile(const Room& room, char tile) const {
        for (const auto& t : touched)
            if (room.at(t.first, t.second) == tile) return true;
        return false;
    }
};

struct Move {
    int dir;        // -1, 0, +1
    int hold;       // frames the direction is held; then S stops the player
    int dirStart;   // frame the direction starts (jump straight up first, then steer)
    bool jump;
    int doubleJump; // -1 none, 0 at the top of the jump, or a frame number
    int dash;       // -1 none, or a frame number
};

std::vector<Move> movesFor(const Abilities& ab) {
    std::vector<Move> moves;
    const int holds[] = {2, 4, 7, 10, 14, 20, 28, 40, 60, 90};
    std::vector<int> djs{-1}, dashes{-1};
    if (ab.doubleJump) djs = {-1, 0, 6, 12};
    if (ab.dash) dashes = {-1, 0, 6, 12};
    for (int dj : djs) moves.push_back({0, 0, 0, true, dj, -1});   // straight up
    for (int dir : {-1, 1})
        for (int hold : holds)
            for (int dash : dashes) {
                moves.push_back({dir, hold, 0, false, -1, dash});  // walk / run off a ledge
                for (int start : {0, 7})
                    for (int dj : djs) moves.push_back({dir, hold, start, true, dj, dash});
            }
    return moves;
}

bool touchesSpikes(const Player& p, const Room& room, const CollisionSystem& cs) {
    return cs.touchesTile(shrink(p.box(), 0.15f), room, tiles::Spike);
}

void noteTouches(const Player& p, const Room& room, Exploration& out) {
    Rect b = shrink(p.box(), 0.15f);
    for (int ty = static_cast<int>(std::floor(b.y)); ty <= static_cast<int>(std::floor(b.y + b.h)); ++ty)
        for (int tx = static_cast<int>(std::floor(b.x)); tx <= static_cast<int>(std::floor(b.x + b.w)); ++tx) {
            char c = room.at(tx, ty);
            if (tiles::isPickup(c) || c == tiles::Checkpoint || c == tiles::Exit) out.touched.insert({tx, ty});
        }
}

Player makePlayer(const Abilities& ab, float x, float y) {
    Player p;
    if (ab.dash) p.unlockDash();
    if (ab.doubleJump) p.unlockDoubleJump();
    p.placeAt(x, y);
    return p;
}

void step(Player& p, const Room& room, const CollisionSystem& cs, const FrameInput& in) {
    p.applyInput(in);
    cs.step(p, room, tune::DT);
    p.tickTimers(cs.touchesTile(p.box(), room, tiles::Veil));
}

// Returns false if the move left the room (exit recorded) or hit spikes.
bool simulate(const Room& room, const CollisionSystem& cs, const Abilities& ab, int sx, int sy, const Move& m,
              Exploration& out, std::pair<int, int>& landed) {
    Player p = makePlayer(ab, static_cast<float>(sx), static_cast<float>(sy));
    step(p, room, cs, {});   // settle onto the ground
    bool usedDouble = false;
    for (int f = 0; f < 160; ++f) {
        FrameInput in;
        if (m.dir != 0 && f >= m.dirStart && f < m.dirStart + m.hold) (m.dir < 0 ? in.left : in.right) = true;
        if (m.dir != 0 && f == m.dirStart + m.hold) in.down = true;   // S: stop dead
        if (m.jump && f == 0) in.jump = true;
        if (m.doubleJump >= 0 && !usedDouble && f > 0) {
            bool now = m.doubleJump == 0 ? p.vy() >= 0 : f == m.doubleJump;
            if (now) {
                in.jump = true;
                usedDouble = true;
            }
        }
        if (f == m.dash) in.dash = true;
        step(p, room, cs, in);
        noteTouches(p, room, out);

        if (p.centerX() < 0) { out.exits[Left] = true; return false; }
        if (p.centerX() >= room.width()) { out.exits[Right] = true; return false; }
        if (p.centerY() < 0) { out.exits[Up] = true; return false; }
        if (p.centerY() >= room.height()) { out.exits[Down] = true; return false; }
        if (touchesSpikes(p, room, cs)) return false;

        bool busy = (m.dir != 0 && f < m.dirStart + m.hold + 6) || p.dashing() || f < 2;
        if (p.onGround() && !busy) {
            landed = {static_cast<int>(std::lround(p.x())), static_cast<int>(std::lround(p.y()))};
            return true;
        }
    }
    return false;
}

// Drops the player from a marker until they land; returns the standing spot.
bool settleFrom(const Room& room, const CollisionSystem& cs, const Abilities& ab, int x, int y,
                std::pair<int, int>& out) {
    Player p = makePlayer(ab, static_cast<float>(x), static_cast<float>(y));
    for (int f = 0; f < 300; ++f) {
        step(p, room, cs, {});
        if (p.onGround()) {
            out = {static_cast<int>(std::lround(p.x())), static_cast<int>(std::lround(p.y()))};
            return true;
        }
        if (p.centerY() >= room.height()) return false;
    }
    return false;
}

Exploration explore(const Room& room, const Abilities& ab, int startX, int startY) {
    CollisionSystem cs;
    Exploration out;
    std::pair<int, int> start;
    if (!settleFrom(room, cs, ab, startX, startY, start)) return out;

    std::vector<Move> moves = movesFor(ab);
    std::queue<std::pair<int, int>> todo;
    todo.push(start);
    out.stands.insert(start);
    while (!todo.empty()) {
        auto [x, y] = todo.front();
        todo.pop();
        for (const Move& m : moves) {
            std::pair<int, int> landed;
            if (!simulate(room, cs, ab, x, y, m, out, landed)) continue;
            if (out.stands.insert(landed).second) todo.push(landed);
        }
    }
    return out;
}

// ---------------------------------------------------------------- checks

int failures = 0;

void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? " OK " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

bool loadRoom(const std::string& id, Room& room) {
    std::string err;
    if (room.load(std::string(ABYSS_DATA_DIR) + "/" + id + ".txt", id, err)) return true;
    std::printf("cannot load %s: %s\n", id.c_str(), err.c_str());
    ++failures;
    return false;
}

Exploration from(const Room& room, char marker, Abilities ab) {
    int x = 0, y = 0;
    if (!room.findSpawn(marker, x, y)) {
        std::printf("  (%s has no '%c' marker)\n", room.id().c_str(), marker);
        ++failures;
        return {};
    }
    return explore(room, ab, x, y);
}

const Abilities NONE{false, false}, DASH{true, false}, ALL{true, true};

void dump(const std::string& id, const Abilities& ab, char marker) {
    Room room;
    if (!loadRoom(id, room)) return;
    Exploration e = from(room, marker, ab);
    for (int y = 0; y < room.height(); ++y) {
        std::string row;
        for (int x = 0; x < room.width(); ++x) row += e.stands.count({x, y}) ? 'o' : room.at(x, y);
        std::printf("%s\n", row.c_str());
    }
    std::printf("stands: %zu  exits L%d R%d U%d D%d\n", e.stands.size(), e.exits[Left], e.exits[Right],
                e.exits[Up], e.exits[Down]);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc >= 3 && std::strcmp(argv[1], "dump") == 0) {
        Abilities ab;
        char marker = 'P';
        for (int i = 3; i < argc; ++i) {
            if (!std::strcmp(argv[i], "dash")) ab.dash = true;
            else if (!std::strcmp(argv[i], "double")) ab.doubleJump = true;
            else if (!std::strcmp(argv[i], "all")) ab = ALL;
            else if (std::strlen(argv[i]) == 1) marker = argv[i][0];
        }
        dump(argv[2], ab, marker);
        return 0;
    }

    Room r1, r2, r3, r4, r5;
    if (!loadRoom("room1", r1) || !loadRoom("room2", r2) || !loadRoom("room3", r3) || !loadRoom("room4", r4) ||
        !loadRoom("room5", r5))
        return 1;

    // ---- 1. The Sump: start of the climb
    {
        Exploration e = from(r1, 'P', NONE);
        check(e.exits[Up], "Sump: the way up is reachable with no abilities");
        check(e.touchedTile(r1, tiles::Checkpoint), "Sump: the lantern is reachable");
        check(!e.touchedTile(r1, tiles::Heart), "Sump: the heart vessel is out of reach at first");
        Exploration later = from(r1, 'T', ALL);
        check(later.touchedTile(r1, tiles::Heart), "Sump: the heart vessel is reachable after Double Jump (backtracking)");
        check(later.exits[Up], "Sump: you can climb back up after dropping in from above");
    }
    // ---- 2. Old Mine: Dash
    {
        Exploration e = from(r2, 'D', NONE);
        check(e.touchedTile(r2, tiles::DashOrb), "Old Mine: the Dash orb is reachable without abilities");
        check(!e.exits[Up], "Old Mine: the way up is blocked without Dash");
        check(e.exits[Down], "Old Mine: you can go back down");
        Exploration d = from(r2, 'D', DASH);
        check(d.exits[Up], "Old Mine: the way up opens with Dash");
        check(from(r2, 'T', DASH).exits[Down], "Old Mine: from the top you can get back down");
    }
    // ---- 3. Sunken Temple: Double Jump
    {
        Exploration e = from(r3, 'D', DASH);
        check(e.touchedTile(r3, tiles::JumpOrb), "Sunken Temple: the Double Jump orb is reachable with Dash");
        check(!e.exits[Up], "Sunken Temple: the way up is blocked without Double Jump");
        check(from(r3, 'D', ALL).exits[Up], "Sunken Temple: the way up opens with Double Jump");
        check(from(r3, 'T', ALL).exits[Down], "Sunken Temple: from the top you can get back down");
    }
    // ---- 4. Warden's Hollow: the seal opens when the boss falls
    {
        int bx, by;
        check(r4.findSpawn('W', bx, by), "Warden's Hollow: the Warden is there");
        Exploration sealed = from(r4, 'D', ALL);
        check(!sealed.exits[Up], "Warden's Hollow: the seal blocks the way up while the Warden lives");
        check(sealed.touchedTile(r4, tiles::Checkpoint), "Warden's Hollow: the lantern is reachable");
        check(sealed.exits[Down], "Warden's Hollow: you can retreat down");
        Room open = r4;
        open.openSeals();
        check(from(open, 'D', ALL).exits[Up], "Warden's Hollow: with the seal broken the way up is open");
    }
    // ---- 5. Abyss Mouth: daylight
    {
        Exploration e = from(r5, 'D', ALL);
        check(e.touchedTile(r5, tiles::Exit), "Abyss Mouth: daylight is reachable");
        check(e.exits[Down], "Abyss Mouth: you can go back down");
    }
    // ---- Every room: enemies stand on something, rooms link both ways
    {
        CollisionSystem cs;
        Player probe;
        for (const Room* r : {&r1, &r2, &r3, &r4, &r5}) {
            bool grounded = true;
            for (const auto& s : r->spawns())
                if (s.kind == 'p' && !tiles::isSolid(r->at(s.x, s.y + 1))) grounded = false;
            check(grounded, r->name() + ": every Husk stands on solid ground");
        }
        check(r1.upNeighbour() == "room2" && r2.downNeighbour() == "room1", "room1 <-> room2 are linked");
        check(r2.upNeighbour() == "room3" && r3.downNeighbour() == "room2", "room2 <-> room3 are linked");
        check(r3.upNeighbour() == "room4" && r4.downNeighbour() == "room3", "room3 <-> room4 are linked");
        check(r4.upNeighbour() == "room5" && r5.downNeighbour() == "room4", "room4 <-> room5 are linked");
    }

    std::printf("\n%s (%d failure%s)\n", failures ? "MAP CHECKS FAILED" : "ALL MAP CHECKS PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
