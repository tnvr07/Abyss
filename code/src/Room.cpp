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

    id_ = roomId;
    name_ = roomId;
    left_.clear();
    right_.clear();
    grid_.clear();
    spawns_.clear();

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line endings
        if (!line.empty() && line[0] == '@') {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(1, eq - 1);
            std::string value = line.substr(eq + 1);
            if (key == "name") name_ = value;
            else if (key == "left") left_ = value;
            else if (key == "right") right_ = value;
            continue;
        }
        grid_.push_back(line);
    }
    while (!grid_.empty() && grid_.back().empty()) grid_.pop_back();

    if (grid_.empty()) {
        error = "Map file has no rows: " + path;
        return false;
    }

    height_ = static_cast<int>(grid_.size());
    width_ = 0;
    for (const auto& row : grid_) width_ = std::max(width_, static_cast<int>(row.size()));
    // Editors often strip trailing spaces, so pad every row back to full width.
    for (auto& row : grid_) row.resize(width_, tiles::Empty);

    for (int ty = 0; ty < height_; ++ty) {
        for (int tx = 0; tx < width_; ++tx) {
            char c = grid_[ty][tx];
            if (isSpawnMarker(c)) {
                spawns_.push_back({c, tx, ty});
                grid_[ty][tx] = tiles::Empty;
            }
        }
    }
    return true;
}

bool Room::inside(int tx, int ty) const {
    return tx >= 0 && ty >= 0 && tx < width_ && ty < height_;
}

char Room::at(int tx, int ty) const {
    return inside(tx, ty) ? grid_[ty][tx] : tiles::Empty;
}

void Room::clearTile(int tx, int ty) {
    if (inside(tx, ty)) grid_[ty][tx] = tiles::Empty;
}

bool Room::findSpawn(char kind, int& tx, int& ty) const {
    for (const auto& s : spawns_) {
        if (s.kind == kind) {
            tx = s.x;
            ty = s.y;
            return true;
        }
    }
    return false;
}
