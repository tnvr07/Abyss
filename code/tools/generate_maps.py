#!/usr/bin/env python3
"""Generates maps/room1.txt .. room5.txt: the climb out of the Abyss.

Optional tool: the maps are plain text and can be edited by hand. Running this
script overwrites them. After any change, run the map checker:

    python3 tools/generate_maps.py && cmake --build build && ./build/map_test

How a room is built (techniques from roguelike map generation, e.g. RogueBasin's
cellular-automata caves and Cogmind-style hand-made set pieces):
  1. Start from solid rock.
  2. Carve the playable spaces: galleries with flat floors (so walking never
     needs a jump), shafts, tunnels. Ceilings get a random "noise" profile.
  3. Roughen the rock edges with a few cellular-automata steps, except near the
     paths and platforms that gameplay depends on ("locked" cells).
  4. Flood-fill from the entrances and fill any cave pocket you can't reach.
  5. Place set pieces: ledges, bridges, machines, spikes, water, veils, seals.
  6. Outline rock that touches open space with '#', decorate, place markers.

Jump distances the layouts are designed around (see src/Tuning.h):
  single jump rises ~3.7 tiles  -> steps of 3 are climbable
  double jump rises ~7.5 tiles  -> steps of 5-6 need it
  a running jump crosses ~8 tiles, a dash adds ~6
"""
import os
import random
import sys

W = 64
SOLID = set(' #=mS')
FLOORISH = set(' #=m')


class Map:
    def __init__(self, height, seed):
        self.h = height
        self.g = [[' '] * W for _ in range(height)]
        self.rng = random.Random(seed)
        self.locked = set()
        self.markers = []

    # ---------------------------------------------------------- carving
    def inside(self, x, y):
        return 0 <= x < W and 0 <= y < self.h

    def fill(self, x0, x1, y0, y1, c):
        for y in range(max(0, y0), min(self.h, y1 + 1)):
            for x in range(max(0, x0), min(W, x1 + 1)):
                self.g[y][x] = c

    def air(self, x0, x1, y0, y1, lock=True):
        self.fill(x0, x1, y0, y1, '.')
        if lock:
            self.lock(x0, x1, y0, y1)

    def lock(self, x0, x1, y0, y1):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.locked.add((x, y))

    def gallery(self, x0, x1, floor, height, jitter=3):
        """Open space with a flat walking floor at row `floor` and a ragged ceiling."""
        ceil = floor - height + 1
        offset = 0
        for x in range(x0, x1 + 1):
            offset = max(0, min(jitter, offset + self.rng.choice((-1, 0, 0, 1))))
            top = ceil - offset
            self.fill(x, x, top, floor, '.')
        # the walking strip (3 rows of headroom, the floor row and the rock under it)
        # must never be roughened
        self.fill(x0, x1, floor + 1, floor + 1, ' ') if floor + 1 < self.h else None
        self.lock(x0, x1, floor - 3, floor + 1)

    def ledge(self, x0, x1, y, kind=' ', thick=1):
        """Something to stand on: rock (' '), a bridge ('=') or machinery ('m').
        Its top surface is row y, so the player stands on row y-1."""
        self.fill(x0, x1, y, y + thick - 1, kind)
        self.lock(x0 - 1, x1 + 1, y - 4, y + thick)

    def pit(self, x0, x1, floor, depth, content='~'):
        """A dip in the floor, filled with water or spikes."""
        self.fill(x0, x1, floor + 1, floor + depth, '.')
        if content:
            self.fill(x0, x1, floor + depth, floor + depth, content) if content == '^' else \
                self.fill(x0, x1, floor + 1, floor + depth, content)
        self.lock(x0 - 1, x1 + 1, floor + 1, floor + depth + 1)

    # ---------------------------------------------------------- organic edges
    def roughen(self, steps=3, chance=0.42):
        """Cellular-automata pass on unlocked cells: bites into rock walls and grows
        stalactites, then smooths so the result looks like natural cave."""
        rng = self.rng

        def rock_neighbours(g, x, y):
            n = 0
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx or dy:
                        nx, ny = x + dx, y + dy
                        if not self.inside(nx, ny) or g[ny][nx] == ' ':
                            n += 1
            return n

        # Seed noise only along the boundary between rock and air.
        for y in range(1, self.h - 1):
            for x in range(1, W - 1):
                if (x, y) in self.locked:
                    continue
                c = self.g[y][x]
                if c not in ' .':
                    continue
                n = rock_neighbours(self.g, x, y)
                if 0 < n < 8 and rng.random() < chance:
                    self.g[y][x] = ' ' if c == '.' else '.'
        # Smooth: the classic 4-5 rule.
        for _ in range(steps):
            new = [row[:] for row in self.g]
            for y in range(1, self.h - 1):
                for x in range(1, W - 1):
                    if (x, y) in self.locked or self.g[y][x] not in ' .':
                        continue
                    n = rock_neighbours(self.g, x, y)
                    if n >= 5:
                        new[y][x] = ' '
                    elif n <= 3:
                        new[y][x] = '.'
            self.g = new

    def keep_reachable(self, starts):
        """Flood fill from the entrances; any open pocket not connected becomes rock."""
        seen = set()
        todo = [s for s in starts if self.g[s[1]][s[0]] not in SOLID]
        while todo:
            x, y = todo.pop()
            if (x, y) in seen or not self.inside(x, y) or self.g[y][x] in SOLID:
                continue
            seen.add((x, y))
            todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
        for y in range(self.h):
            for x in range(W):
                if self.g[y][x] not in SOLID and (x, y) not in seen:
                    self.g[y][x] = ' '

    # ---------------------------------------------------------- finishing
    def seal_border(self, holes):
        """Close the outer edge of the map except at the real exits (x0, x1, y0, y1)."""
        keep = set()
        for x0, x1, y0, y1 in holes:
            for y in range(y0, y1 + 1):
                for x in range(x0, x1 + 1):
                    keep.add((x, y))
        for y in range(self.h):
            for x in range(W):
                edge = x in (0, W - 1) or y in (0, self.h - 1)
                if edge and (x, y) not in keep and self.g[y][x] not in ' E':
                    self.g[y][x] = ' '

    def walls(self):
        new = [row[:] for row in self.g]
        for y in range(self.h):
            for x in range(W):
                if self.g[y][x] != ' ':
                    continue
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        nx, ny = x + dx, y + dy
                        if self.inside(nx, ny) and self.g[ny][nx] not in ' #':
                            new[y][x] = '#'
        self.g = new

    def standable(self, x, y):
        return self.g[y][x] == '.' and y + 1 < self.h and self.g[y + 1][x] in FLOORISH

    def scatter(self, tile, chance, where='floor', rows=None):
        for y in range(1, self.h - 1):
            if rows and not (rows[0] <= y <= rows[1]):
                continue
            for x in range(1, W - 1):
                if self.g[y][x] != '.':
                    continue
                ok = False
                if where == 'floor':
                    ok = self.standable(x, y)
                elif where == 'wall':
                    ok = self.g[y][x - 1] == '#' or self.g[y][x + 1] == '#'
                elif where == 'ceiling':
                    ok = self.g[y - 1][x] == '#'
                if ok and self.rng.random() < chance:
                    self.g[y][x] = tile

    def column(self, x, y0, y1):
        for y in range(y0, y1 + 1):
            if self.g[y][x] == '.':
                self.g[y][x] = '|'

    def put(self, x, y, c):
        self.g[y][x] = c

    def mark(self, x, y, c):
        self.markers.append((x, y, c))

    def write(self, path, name, links):
        for x, y, c in self.markers:
            self.g[y][x] = c
        lines = ['@name=' + name] + ['@%s=%s' % kv for kv in links.items()]
        lines += [''.join(row).rstrip() for row in self.g]
        with open(path, 'w') as f:
            f.write('\n'.join(lines) + '\n')


# =============================================================== 1. The Sump
def the_sump():
    """The bottom of the Abyss. Flooded caves; the climb starts up the eastern shaft."""
    m = Map(40, seed=11)
    m.gallery(1, 62, floor=35, height=8)                 # the flooded floor of the Abyss
    m.pit(14, 18, 35, 2); m.pit(29, 31, 35, 1); m.pit(40, 45, 35, 2)
    m.air(46, 62, 4, 27, lock=False)                      # eastern shaft
    m.lock(46, 62, 4, 27)
    # zig-zag ledges up the shaft, 3 rows apart (single jumps)
    m.ledge(55, 61, 33); m.ledge(47, 52, 30, '='); m.ledge(55, 61, 27)
    m.ledge(47, 52, 24, 'm', 2); m.ledge(55, 61, 21, '='); m.ledge(47, 52, 18)
    m.ledge(55, 61, 15, '='); m.ledge(48, 53, 12, 'm', 2); m.ledge(55, 60, 9)
    m.ledge(48, 53, 6, '=')
    m.air(50, 61, 1, 3); m.air(58, 61, 0, 0)              # top of the shaft and the hole up to the Old Mine
    m.ledge(55, 58, 3)
    # the western grotto: a side cave with a heart vessel on a high shelf (Double Jump)
    m.gallery(3, 30, floor=20, height=9)
    m.air(31, 45, 17, 20)                                 # tunnel from the shaft
    m.ledge(4, 9, 15)                                     # shelf 5 tiles up: needs Double Jump
    m.air(4, 9, 11, 14)
    m.roughen()
    m.keep_reachable([(5, 35), (40, 20)])
    m.seal_border([(58, 61, 0, 0)])
    m.walls()
    m.scatter('"', 0.22, 'floor'); m.scatter(',', 0.05, 'floor'); m.scatter('*', 0.03, 'wall', rows=(10, 22))
    m.mark(5, 35, 'P'); m.mark(9, 35, 'C'); m.mark(6, 14, 'h')
    m.mark(24, 35, 'p'); m.mark(52, 35, 'p'); m.mark(18, 20, 'p')
    m.mark(53, 14, 'c'); m.mark(15, 14, 'c')
    m.mark(60, 1, 'T')
    return m


# =============================================================== 2. Old Mine
def old_mine():
    """Abandoned workings: a tall shaft of bridges and machinery. The Dash orb lies in
    the western gallery; at the top, an energy veil seals the way up."""
    m = Map(48, seed=22)
    m.gallery(20, 62, floor=44, height=7)                 # pithead gallery
    m.air(59, 61, 45, 47)                                 # hole down to the Sump
    m.pit(46, 50, 44, 1, '^')
    # western gallery with the Dash orb
    m.gallery(2, 19, floor=44, height=16)
    m.ledge(3, 8, 42, '='); m.ledge(11, 16, 39, '='); m.ledge(3, 8, 36, 'm', 2); m.ledge(11, 16, 33, '=')
    # the main shaft: bridges and machines every 3 rows, alternating sides
    m.air(24, 44, 3, 38, lock=False)
    m.lock(24, 44, 3, 38)
    for i, row in enumerate(range(42, 8, -3)):
        left = i % 2 == 0
        kind = 'm' if i % 3 == 1 else '='
        if left:
            m.ledge(26, 32, row, kind, 2 if kind == 'm' else 1)
        else:
            m.ledge(35, 42, row, kind, 2 if kind == 'm' else 1)
    m.ledge(19, 30, 7)                                    # the tunnel floor reaches into the shaft
    # side gallery off the shaft (rest stop)
    m.gallery(45, 60, floor=25, height=5)
    # the veil tunnel at the top and the chamber beyond it
    m.air(3, 23, 3, 6)
    m.fill(18, 18, 3, 6, 'B')                             # energy veil: only a Dash gets through
    m.ledge(8, 11, 4)                                     # step up to the hole
    m.air(6, 8, 0, 2)                                     # hole up to the Sunken Temple
    m.roughen()
    m.keep_reachable([(56, 44), (8, 44), (5, 5), (30, 20)])
    m.seal_border([(59, 61, 47, 47), (6, 8, 0, 0)])
    m.walls()
    m.fill(18, 18, 2, 2, '#'); m.fill(18, 18, 7, 7, '#')
    m.scatter(',', 0.08, 'floor'); m.scatter('*', 0.06, 'wall'); m.scatter('"', 0.04, 'floor')
    m.mark(56, 44, 'D'); m.mark(7, 1, 'T'); m.mark(13, 32, 'd')
    m.mark(30, 44, 'p'); m.mark(52, 25, 'p')
    m.mark(33, 22, 'c'); m.mark(38, 13, 'c'); m.mark(10, 30, 'c')
    m.mark(54, 44, 'C')
    return m


# =============================================================== 3. Sunken Temple
def sunken_temple():
    """A drowned cathedral. In the east tower, Dash across to the perch with the
    Double Jump; the way up is a chimney whose ledges are 6 rows apart."""
    m = Map(50, seed=33)
    m.gallery(2, 61, floor=46, height=10)                 # the nave
    m.air(6, 8, 47, 49)                                   # hole down to the Old Mine
    m.pit(20, 23, 46, 2); m.pit(36, 39, 46, 2)
    # east tower: a stair of single jumps up to the chapel
    m.air(44, 61, 28, 36, lock=False); m.lock(44, 61, 30, 36)
    m.ledge(55, 60, 44, 'm', 2); m.ledge(46, 51, 41, '='); m.ledge(55, 60, 38)
    m.ledge(44, 52, 35)                                   # chapel floor
    # the shrine beside the chapel, behind an energy veil (Dash)
    m.air(36, 43, 31, 34); m.ledge(36, 43, 35)
    m.fill(43, 43, 31, 34, 'B')
    # chimney up the middle: ledges 6 rows apart (needs Double Jump)
    m.air(17, 34, 5, 36, lock=False)
    m.lock(17, 34, 5, 36)
    m.ledge(19, 24, 41, 'm', 2); m.ledge(28, 33, 35); m.ledge(19, 24, 29, '=')
    m.ledge(28, 33, 23, 'm', 2); m.ledge(19, 24, 17); m.ledge(28, 33, 11, '=')
    m.gallery(2, 34, floor=4, height=4)                   # the upper cloister
    m.air(17, 26, 5, 5)                                   # the chimney opens into it
    m.air(4, 6, 0, 0)                                     # hole up to Warden's Hollow
    m.roughen(chance=0.35)
    m.keep_reachable([(10, 46), (55, 33), (5, 1), (25, 20)])
    m.seal_border([(6, 8, 49, 49), (4, 6, 0, 0)])
    m.walls()
    m.fill(43, 43, 30, 30, '#'); m.fill(43, 43, 35, 35, '#')
    for x in (10, 14, 40):
        m.column(x, 37, 45)
    m.scatter(',', 0.07, 'floor'); m.scatter('"', 0.05, 'floor'); m.scatter('*', 0.02, 'wall')
    m.mark(10, 46, 'D'); m.mark(5, 1, 'T'); m.mark(38, 34, 'j'); m.mark(4, 46, 'C')
    m.mark(28, 46, 'p'); m.mark(46, 46, 'p'); m.mark(31, 4, 'p')
    m.mark(30, 30, 'c'); m.mark(22, 12, 'c'); m.mark(50, 31, 'c')
    return m


# =============================================================== 4. Warden's Hollow
def wardens_hollow():
    """The Warden guards the last seal. Beat it and the seal above crumbles."""
    m = Map(26, seed=44)
    m.gallery(1, 62, floor=22, height=12, jitter=2)       # the arena
    m.air(4, 6, 23, 25)                                   # hole down to the Sunken Temple
    m.ledge(1, 9, 19, '=')                                # perch by the entrance
    m.air(1, 9, 15, 18)
    m.ledge(46, 52, 17, '='); m.ledge(54, 61, 12)         # climb toward the seal (Double Jump)
    m.air(54, 61, 8, 11)
    m.air(55, 58, 0, 7)
    m.fill(55, 58, 7, 7, 'S')                             # the seal
    m.ledge(59, 61, 4); m.air(59, 61, 1, 3)
    m.roughen(chance=0.3, steps=2)
    m.keep_reachable([(9, 22), (57, 2)])
    m.seal_border([(4, 6, 25, 25), (55, 58, 0, 0)])
    m.walls()
    m.fill(54, 54, 7, 7, '#'); m.fill(59, 59, 7, 7, '#')
    for x in (16, 32, 48):
        m.column(x, 12, 21)
    m.scatter(',', 0.08, 'floor')
    m.mark(9, 22, 'D'); m.mark(56, 1, 'T'); m.mark(4, 18, 'C'); m.mark(40, 22, 'W')
    return m


# =============================================================== 5. Abyss Mouth
def abyss_mouth():
    """The final climb, using everything: double jumps up the west shaft, a dash over
    a long spike run, and daylight pouring in from the top."""
    m = Map(34, seed=55)
    m.gallery(30, 62, floor=30, height=7)                 # landing cavern
    m.air(55, 58, 31, 33)                                 # hole down to Warden's Hollow
    m.pit(37, 41, 30, 1, '^')
    m.ledge(31, 35, 28, '=')                              # step up to the west hall
    m.gallery(4, 33, floor=26, height=7)                  # west hall
    m.pit(13, 17, 26, 1, '^')
    m.air(2, 10, 6, 21, lock=False); m.lock(2, 10, 6, 21) # west shaft: ledges 6 rows apart
    m.ledge(2, 6, 21, 'm', 2); m.ledge(6, 10, 15, '='); m.ledge(2, 6, 9)
    m.gallery(10, 44, floor=14, height=6)                 # the spike run
    m.fill(22, 33, 14, 14, '^')                           # 12 tiles of spikes: jump + dash
    m.air(45, 60, 3, 14, lock=False); m.lock(45, 60, 3, 14)
    m.ledge(46, 50, 12); m.ledge(52, 58, 7, '=')
    m.gallery(18, 44, floor=3, height=3, jitter=0)        # the last hall
    m.air(18, 60, 0, 0)
    m.roughen(chance=0.35, steps=2)
    m.keep_reachable([(52, 30)])
    m.fill(18, 60, 0, 0, 'E')                             # daylight
    m.seal_border([(55, 58, 33, 33)])
    m.walls()
    m.scatter('"', 0.18, 'floor'); m.scatter('*', 0.05, 'wall')
    m.mark(52, 30, 'D'); m.mark(46, 30, 'C')
    m.mark(22, 26, 'p'); m.mark(40, 14, 'p'); m.mark(52, 10, 'c'); m.mark(20, 20, 'c'); m.mark(30, 9, 'c')
    return m


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', 'maps')
    rooms = [
        ('room1', the_sump(), 'The Sump', {'up': 'room2'}),
        ('room2', old_mine(), 'Old Mine', {'up': 'room3', 'down': 'room1'}),
        ('room3', sunken_temple(), 'Sunken Temple', {'up': 'room4', 'down': 'room2'}),
        ('room4', wardens_hollow(), "Warden's Hollow", {'up': 'room5', 'down': 'room3'}),
        ('room5', abyss_mouth(), 'Abyss Mouth', {'down': 'room4'}),
    ]
    for rid, m, name, links in rooms:
        m.write(os.path.join(out, rid + '.txt'), name, links)
        print('wrote', rid, name, '%dx%d' % (W, m.h))


if __name__ == '__main__':
    main()
