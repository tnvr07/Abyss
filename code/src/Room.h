#pragma once

#include <string>
#include <vector>

// Tile characters used in the map files (maps/*.txt).
namespace tiles {
constexpr char Empty = ' ';
constexpr char Wall = '#';
constexpr char Platform = '=';
constexpr char Spike = '^';
constexpr char Veil = 'B';        // solid unless the player is dashing
constexpr char Checkpoint = 'C';
constexpr char DashOrb = 'd';
constexpr char JumpOrb = 'j';
constexpr char Heart = '+';

inline bool isSolid(char c) { return c == Wall || c == Platform; }
inline bool isPickup(char c) { return c == DashOrb || c == JumpOrb || c == Heart; }
}  // namespace tiles

// Spawn markers are removed from the grid when a room loads:
//   P player start   L entry when arriving from the left   R entry from the right
//   p patrol enemy   c chaser (bat)   W boss (bottom-left cell)
struct SpawnPoint {
    char kind;
    int x, y;
};

class Room {
public:
    bool load(const std::string& path, const std::string& id, std::string& error);

    bool inside(int tx, int ty) const;
    char at(int tx, int ty) const;  // ' ' outside the grid
    void set(int tx, int ty, char c);
    bool findSpawn(char kind, int& tx, int& ty) const;

    std::string id;
    std::string name;
    std::string left, right;  // ids of neighbouring rooms, empty if none
    int width = 0, height = 0;
    std::vector<std::string> grid;
    std::vector<SpawnPoint> spawns;
};
