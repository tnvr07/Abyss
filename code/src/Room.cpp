#include "Room.h"

#include <algorithm>
#include <fstream>

namespace {
bool isSpawnMarker(char c) {
    return c == 'P' || c == 'L' || c == 'R' || c == 'p' || c == 'c' || c == 'W';
}
}  // namespace

bool Room::load(const std::string& path, const std::string& roomId, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "Could not open map file: " + path;
        return false;
    }

    id = roomId;
    name = roomId;
    grid.clear();
    spawns.clear();

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line endings
        if (!line.empty() && line[0] == '@') {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(1, eq - 1);
            std::string value = line.substr(eq + 1);
            if (key == "name") name = value;
            else if (key == "left") left = value;
            else if (key == "right") right = value;
            continue;
        }
        grid.push_back(line);
    }
    while (!grid.empty() && grid.back().empty()) grid.pop_back();

    if (grid.empty()) {
        error = "Map file has no rows: " + path;
        return false;
    }

    height = static_cast<int>(grid.size());
    width = 0;
    for (const auto& row : grid) width = std::max(width, static_cast<int>(row.size()));
    // Editors often strip trailing spaces, so pad every row back to full width.
    for (auto& row : grid) row.resize(width, tiles::Empty);

    for (int ty = 0; ty < height; ++ty) {
        for (int tx = 0; tx < width; ++tx) {
            char c = grid[ty][tx];
            if (isSpawnMarker(c)) {
                spawns.push_back({c, tx, ty});
                grid[ty][tx] = tiles::Empty;
            }
        }
    }
    return true;
}

bool Room::inside(int tx, int ty) const {
    return tx >= 0 && ty >= 0 && tx < width && ty < height;
}

char Room::at(int tx, int ty) const {
    return inside(tx, ty) ? grid[ty][tx] : tiles::Empty;
}

void Room::set(int tx, int ty, char c) {
    if (inside(tx, ty)) grid[ty][tx] = c;
}

bool Room::findSpawn(char kind, int& tx, int& ty) const {
    for (const auto& s : spawns) {
        if (s.kind == kind) {
            tx = s.x;
            ty = s.y;
            return true;
        }
    }
    return false;
}
