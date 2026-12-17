#pragma once

#include <string>
#include <vector>

// Tile characters used in the map files (maps/*.txt). See README.md for a picture of each.
namespace tiles {
constexpr char Void = ' ';        // solid rock between chambers (drawn black)
constexpr char Air = '.';         // open space inside a chamber (drawn as dim dots)
constexpr char Wall = '#';
constexpr char Bridge = '=';      // solid walkway, drawn as a bridge
constexpr char Machine = 'm';     // solid machinery, drawn as a box-drawing block
constexpr char Column = '|';      // background column (you pass in front of it)
constexpr char Debris = ',';      // background rubble
constexpr char Door = '+';        // open doorway
constexpr char Spike = '^';
constexpr char Veil = 'B';        // solid unless the player is dashing
constexpr char Checkpoint = 'C';
constexpr char DashOrb = 'd';
constexpr char JumpOrb = 'j';
constexpr char Heart = 'h';

inline bool isSolid(char c) { return c == Wall || c == Bridge || c == Machine || c == Void; }
inline bool isPickup(char c) { return c == DashOrb || c == JumpOrb || c == Heart; }
}  // namespace tiles

// Spawn markers are removed from the grid when a room loads:
//   P player start   L entry when arriving from the left   R entry from the right
//   p patrol enemy   c chaser (bat)   W boss (bottom-left cell)
struct SpawnPoint {
    char kind;
    int x, y;
};

// One screen of the world, loaded from a text file.
class Room {
public:
    bool load(const std::string& path, const std::string& id, std::string& error);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& leftNeighbour() const { return left_; }
    const std::string& rightNeighbour() const { return right_; }
    int width() const { return width_; }
    int height() const { return height_; }

    bool inside(int tx, int ty) const;
    char at(int tx, int ty) const;  // Void outside the grid
    void clearTile(int tx, int ty);  // e.g. once a pickup is collected
    bool findSpawn(char kind, int& tx, int& ty) const;
    const std::vector<SpawnPoint>& spawns() const { return spawns_; }

private:
    std::string id_;
    std::string name_;
    std::string left_, right_;  // ids of neighbouring rooms, empty if none
    int width_ = 0, height_ = 0;
    std::vector<std::string> grid_;
    std::vector<SpawnPoint> spawns_;
};
