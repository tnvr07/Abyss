# Abyss: playable prototype

A first vertical slice of the game from the proposal: a real-time Metroidvania that runs in the terminal. It has five connected rooms, two abilities that open new paths, two enemy types, a boss, checkpoints, a map and a plain-text save file.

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

## Room colours

The Sump uses deep teal and lime. Old Mine pairs copper with ice blue. Sunken Temple uses indigo and mint, Warden’s Hollow uses garnet and amber, and Abyss Mouth fades from violet into dawn gold.

The maps still define all collisions, routes and pickups. Roots, chains, arches, banners and stars are dim scenery. The selected player lights the nearby rock. Golden gates, orbs, water and crystals also light their surroundings. Edit the five palette rows in `src/RoomArt.h` to tune the colours.

On Linux and macOS, the renderer detects true colour through `COLORTERM` or VS Code. Other terminals use curses with a smaller palette. The plain character flag `--ascii` works in either mode.

```bash
ABYSS_COLOR=rgb ./build/abyss       # force 24-bit colour on a compatible terminal
ABYSS_COLOR=indexed ./build/abyss   # force the curses palette
```

## Choose your character

On the title screen, use **1–5**, **A/D** or **Left/Right**. Press **Enter** to begin or continue. Press **Q** to quit without starting.

| Key | Roster ID | Character |
|---|---|---|
| 1 | 18 | Monk |
| 2 | 50 | Sentry |
| 3 | 68 | Lancer |
| 4 | 70 | Dagger |
| 5 | 82 | Shade |

All five share the same abilities, attack range and one-tile hitbox at their feet. In tight spaces and near obstacles or enemies, a compact symbol keeps the path visible. Use `--ascii` for plain text versions of all five designs.

Saving at a gate remembers your character. Older saves start with Monk highlighted. You can change characters before resuming without resetting your progress.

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

## The climb

You fall to the bottom of the Abyss. The only way out is **up**, through five areas stacked on top of each other. Each area is several screens tall and the camera scrolls with you. Press **M** to see where you are.

| Area (bottom to top) | What happens |
|---|---|
| 1. The Sump | Flooded caves where you land. Husks, Shades, the first gate, and a zig-zag shaft up the east side. A heart vessel sits on a shelf in the western grotto, too high for now. |
| 2. Old Mine | A tall shaft of bridges and machinery. The **Dash** orb is in the western gallery. At the top, an energy veil blocks the tunnel to the way up, and only a dash gets through. |
| 3. Sunken Temple | A columned nave. In the east tower, a shrine behind a veil holds the **Double Jump**. The way up is a chimney whose ledges are 6 rows apart. |
| 4. Warden's Hollow | Boss fight. The Warden alternates a charge (it flashes first) with a leap, speeds up below half health, and is stunned when it hits a wall. Beating it breaks the red seal above. |
| 5. Abyss Mouth | The final climb uses everything: double jumps, a dash over a long run of spikes, then daylight. Touch it to escape. |

Go back down to the Sump with Double Jump to collect the heart vessel.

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
  Character.h            selectable portraits, ASCII fallbacks and roster IDs
  Entity.h               shared base: position, velocity, health, sprite (protected data, public methods)
  Player.*               abilities, energy, combos, dash, down strike, damage and healing
  Enemy.*                Enemy base + PatrolEnemy, ChaserEnemy, Boss (state machine)
  Projectile.*           thrown knives
  CollisionSystem.*      gravity, tile collisions (sub-stepped so a dash never tunnels)
  CombatSystem.*         sword hits, bounces, knives, contact damage, rewards
  Hud.*                  status bar, messages, map screen, title, pop-up panels
  Renderer.*             ncurses wrapper; colours, room, sprites, panels
  RoomArt.h              room palettes, lighting and materials
  RgbScreen.h            optional true colour terminal output
  InputHandler.*         raw keys -> game actions
  SaveManager.*          checkpoint progress as key=value text
  Room.*                 loads maps/*.txt
  Game.*                 owns the world and runs the loop
  Tuning.h               every gameplay number in one place
maps/room1..5.txt        the rooms, editable in any text editor
tests/physics_test.cpp   28 checks on small built-in rooms: jumps, dash, veils, enemies, boss, combat, saving
tests/map_test.cpp       plays every real map with the real physics and checks the ability gates
tools/generate_maps.py   optional: regenerates maps/*.txt (caves + hand-placed set pieces)
```

## Editing rooms

Rooms are plain text, 64 columns wide and as tall as you like; the camera scrolls. They're drawn in a roguelike style. The renderer joins adjacent `#` tiles into outlines. All five rooms use heavy borders with square corners (`┏━┓`, `┃`, `┗━┛`) and matching junctions. Background decorations keep their thinner strokes. A lone block uses `╳`. Dots mark traversable space. Spaces are solid black rock between chambers.

Lines starting with `@` set the area's name and its neighbours: `@up=`, `@down=`, `@left=`, `@right=`. An exit is a gap in the map's outer border. Leave through the top and you arrive at the next area's `D` marker. Drop through the bottom and you arrive at the area below's `T` marker.

The game turns simple map letters into joined-up symbols:

| In the map file | On screen | Meaning |
|---|---|---|
| `.` | `.` (dim) | open space inside a chamber |
| ` ` (space) | nothing | solid rock |
| `#` | connected lines (`#` in ASCII) | solid rock wall |
| `+` | orange `+` | doorway |
| `=` | `╞════╡` | bridge you can stand on |
| `m` | `┌──┐ │■ ■│ └──┘` | machinery block you can stand on (any rectangle) |
| `\|` | tinted `╤ ║ ■` | background column (you walk in front of it) |
| `,` `"` `*` | `[ % ×`  `♣`  `♦` | background rubble, fungus, crystals |
| `~` | blue `≈` | shallow water (you wade through it) |
| `^` | red `^` | spikes |
| `B` | purple `¦` | energy veil (only a Dash gets through) |
| `S` | red `▓` | seal (opens when the Warden falls) |
| `E` | gold `☼` | daylight: touch it to escape the Abyss |
| `C` | golden gate | walk through the bottom centre to heal and save |
| `d` / `j` / `h` | `»` / `Y` / `♥` | Dash orb / Double Jump orb / heart vessel |
| `P` | selected character | player start (room1) |
| `L` `R` `D` `T` | | where you arrive from the left / right / below / above |
| `p` / `c` / `W` | `♞` (`g` in ASCII) / `V` / the Warden | patrolling Husk / flying Shade / boss (its bottom-left cell) |

A single jump rises about 3.7 tiles, a double jump about 7.5, a running jump crosses about 8 tiles, and a dash adds about 6. So a ledge 3 tiles up is reachable, while 5 or more needs Double Jump.

**After editing a map, run `./build/map_test`.** It explores the room the way a player could and tells you if a gate can be skipped or a path is impossible. `./build/map_test dump room2 D dash` prints the map with every spot you can stand on marked `o`. That example starts at the `D` marker with Dash unlocked.

### How the maps were made

`tools/generate_maps.py` uses two techniques from roguelike development:
- **Cellular-automata caves** (as described on RogueBasin): the rock edges get random bites and stalactites, then are smoothed, and a flood fill removes pockets you can't reach.
- **Hand-placed set pieces** in the style of Cogmind's prefabs: ledges, mine bridges, machines, temple columns, veils and the seal.

The layout follows the Metroidvania rule that once the player can move further, platforms are placed further apart and higher up.
