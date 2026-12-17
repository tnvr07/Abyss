cmake_minimum_required(VERSION 3.16)
project(Abyss VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # lets VS Code's C++ extension find headers

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# ncurses on Linux/macOS, PDCurses (or ncurses from MSYS2) on Windows.
# The wide-character build (ncursesw) is needed to draw Unicode symbols.
if(NOT WIN32)
    set(CURSES_NEED_NCURSES TRUE)
    set(CURSES_NEED_WIDE TRUE)
    # A build folder made by an older version may remember the non-Unicode
    # ncurses. Forget it so the wide one is found (otherwise symbols print as "M-").
    if(CURSES_NCURSES_LIBRARY AND NOT CURSES_NCURSES_LIBRARY MATCHES "ncursesw")
        unset(CURSES_NCURSES_LIBRARY CACHE)
        unset(CURSES_CURSES_LIBRARY CACHE)
        unset(CURSES_FORM_LIBRARY CACHE)
        unset(CURSES_INCLUDE_PATH CACHE)
    endif()
endif()
find_package(Curses REQUIRED)

add_executable(abyss
    src/main.cpp
    src/Game.cpp
    src/Renderer.cpp
    src/InputHandler.cpp
    src/CollisionSystem.cpp
    src/Player.cpp
    src/Enemy.cpp
    src/Projectile.cpp
    src/CombatSystem.cpp
    src/Hud.cpp
    src/Room.cpp
    src/SaveManager.cpp
)

target_include_directories(abyss PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(abyss PRIVATE ${CURSES_LIBRARIES})

# The game finds its maps here, so it runs from any folder.
target_compile_definitions(abyss PRIVATE ABYSS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/maps" NCURSES_WIDECHAR=1)

if(MSVC)
    target_compile_options(abyss PRIVATE /W4)
else()
    target_compile_options(abyss PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Headless tests for physics, ability gates and saving (no terminal needed).
enable_testing()
add_executable(physics_test
    tests/physics_test.cpp
    src/CollisionSystem.cpp
    src/Player.cpp
    src/Enemy.cpp
    src/Projectile.cpp
    src/CombatSystem.cpp
    src/Room.cpp
    src/SaveManager.cpp
)
target_compile_definitions(physics_test PRIVATE ABYSS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/maps")
add_test(NAME physics COMMAND physics_test)

# Map checker: plays every room with the real physics and checks the ability gates.
add_executable(map_test
    tests/map_test.cpp
    src/CollisionSystem.cpp
    src/Player.cpp
    src/Projectile.cpp
    src/Room.cpp
)
target_compile_definitions(map_test PRIVATE ABYSS_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/maps")
if(NOT MSVC)
    target_compile_options(map_test PRIVATE -O2)   # it simulates millions of frames
endif()
add_test(NAME maps COMMAND map_test)
