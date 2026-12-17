# Abyss: playable prototype

A first vertical slice of the game from the proposal: a real-time Metroidvania that runs in the terminal. It has four connected rooms, two abilities that open new paths, two enemy types, a boss, checkpoints, a map and a plain-text save file.

## Build and run (Linux)

```bash
sudo apt install build-essential cmake libncurses-dev   # once
cd code
cmake -S . -B build
cmake --build build
./build/abyss            # continue from the save file if there is one
./build/abyss --new      # start over
```

In VS Code, open the integrated terminal (Ctrl+`) and run the same commands. If you use the **CMake Tools** extension, it will find `CMakeLists.txt` automatically.

Use a terminal of at least **80 x 24** with UTF-8 (the default on Ubuntu). If the symbols look broken, run `./build/abyss --ascii` for plain ASCII. Run the tests with `ctest --test-dir build --output-on-failure`.

**Windows:** install MSYS2, then run `pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ncurses` and build the same way. Only `Renderer.cpp` touches the terminal library, so switching to PDCurses only changes that file.

## Controls

| Action | Key |
|---|---|
| Move | A / D or arrow keys |
| Jump (again in midair for Double Jump) | Space or W |
| Attack (third hit in a row is a heavy strike) | J |
| Down strike: bounces off enemies and spikes | S then J, in midair |
| Dash: dodges attacks and passes through veils | K |
| Throw knife (1 energy) | L |
| Heal (3 energy) | H |
| Map | M |
| Quit | Q |

> **Tip:** terminals pause before a held key starts repeating, so movement can stutter for a moment. A shorter key-repeat delay in your OS keyboard settings makes it much smoother. On X11 you can run `xset r rate 200 40`.

## The slice

| Room | What happens |
|---|---|
| Sunken Gate | Tutorial room with a patrolling Husk and the first lantern (checkpoint). There's a heart vessel on a ledge that's too high for now. |
| Old Mine | Spike pits, flying Shades, and the **Dash** orb. A shimmering veil blocks the exit, and only a dash gets through. |
| Drowned Temple | The **Double Jump** orb and a lantern. The way on is on top of a wall six tiles high. |
| Warden's Hollow | Boss fight. The Warden alternates a charge (it flashes first) with a leap, and speeds up below half health. Hitting a wall stuns it. |

Backtrack to the Sunken Gate with Double Jump to collect the heart vessel.

## How the code maps to the proposal

Every frame runs the five steps from the proposal's game loop (`Game::tick`):

1. **Read input:** `InputHandler` (non-blocking, so the loop stays at 30 updates per second)
2. **Update the player and enemies:** `Player::applyInput`, `Enemy::think`
3. **Apply gravity and collisions:** `CollisionSystem::step`
4. **Handle rooms, hazards, pickups and checkpoints:** `Game`, `Player`, `SaveManager`; fights are settled by `CombatSystem`
5. **Draw:** `Renderer` (the only file that includes curses) and `Hud`

### Object-oriented design

| Principle | Where it shows |
|---|---|
| **Encapsulation** | All class data is `private` or `protected`. Other classes ask an object to act (`player.takeHit()`, `player.throwKnife()`, `room.clearTile()`) instead of editing its fields. |
| **Inheritance** | `Entity` → `Player`, `Projectile`, `Enemy`; `Enemy` → `PatrolEnemy`, `ChaserEnemy`, `Boss`. |
| **Polymorphism** | `Game` holds a list of `Enemy` pointers and calls `think()`, `sprite()`, `color()`, `isBoss()`, `showsHealthBar()` without knowing the kind of enemy. |
| **Abstraction** | `Renderer` hides ncurses/PDCurses; `InputHandler` turns raw keys into actions; `CollisionSystem` hides the tile maths. |

Plain `struct`s are used only for simple data with no behaviour: `Rect`, `FrameInput`, `SpawnPoint`, `Progress` (save data) and `Hud::MapRoom`.

```
src/
  Entity.h               shared base: position, velocity, health, sprite (protected data, public methods)
  Player.*               abilities, energy, combos, dash, down strike, damage and healing
  Enemy.*                Enemy base + PatrolEnemy, ChaserEnemy, Boss (state machine)
  Projectile.*           thrown knives
  CollisionSystem.*      gravity, tile collisions (sub-stepped so a dash never tunnels)
  CombatSystem.*         sword hits, bounces, knives, contact damage, rewards
  Hud.*                  status bar, messages, map screen, title, pop-up panels
  Renderer.*             ncurses wrapper; colours, room, sprites, panels
  InputHandler.*         raw keys -> game actions
  SaveManager.*          checkpoint progress as key=value text
  Room.*                 loads maps/*.txt
  Game.*                 owns the world and runs the loop
  Tuning.h               every gameplay number in one place
maps/room1..4.txt        the rooms, editable in any text editor
tests/physics_test.cpp   27 checks: jumps, ability gates, enemies, boss, combat, energy, saving
```

## Editing rooms

Rooms are plain text, 64 x 18, drawn in a roguelike style. Chambers are outlined with `#` walls and filled with `.` floor dots. Spaces are solid black rock between chambers. Lines starting with `@` set the room's name and its left and right neighbours.

The game turns some map letters into joined-up symbols, so you only type simple characters:

| In the map file | On screen | Meaning |
|---|---|---|
| `.` | `.` (dim) | open space inside a chamber |
| ` ` (space) | nothing | solid rock |
| `#` | `#` | wall |
| `+` | orange `+` | doorway (exits sit on the left and right edges) |
| `=` | `╞■═■═╡` | bridge you can stand on |
| `m` | `┌──┐ │■ ■│ └──┘` | machinery block you can stand on (any rectangle) |
| `\|` | brown `╤ ║ ■` | background column (you walk in front of it) |
| `,` | `[ % ×` | background rubble |
| `^` | red `^` | spikes |
| `B` | purple `¦` | energy veil (only a Dash gets through) |
| `C` | green `Î` | lantern checkpoint |
| `d` / `j` / `h` | `»` / `Y` / `♥` | Dash orb / Double Jump orb / heart vessel |
| `P` | `@` | player start (room1) |
| `L` / `R` | | where you appear when entering from the left / right |
| `p` / `c` / `W` | `g` / `V` / the Warden | patrolling Husk / flying Shade / boss (its bottom-left cell) |

A single jump rises about 3.7 tiles, and a double jump about 7.5. So a ledge 3 tiles up is reachable, while 5 or more needs Double Jump. `physics_test` checks these gates whenever you change `Tuning.h` or the maps.
