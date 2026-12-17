#include "Room.h"

#include <algorithm>
#include <fstream>

namespace {
bool isSpawnMarker(char c) {
    return c == 'P' || c == 'L' || c == 'R' || c == 'D' || c == 'T' || c == 'p' || c == 'c' || c == 'W';
}
}  // namespace

bool Room::load(const std::string& path, const std::string& roomId, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "Could not open map file: " + path;
        return false;
    }
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(line);
    if (!loadFromLines(lines, roomId, error)) {
        error += " (" + path + ")";
        return false;
    }
    return true;
}

bool Room::loadFromLines(const std::vector<std::string>& lines, const std::string& roomId, std::string& error) {
    id_ = roomId;
    name_ = roomId;
    left_.clear();
    right_.clear();
    up_.clear();
    down_.clear();
    grid_.clear();
    spawns_.clear();

    for (std::string line : lines) {
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line endings
        if (!line.empty() && line[0] == '@') {
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(1, eq - 1);
            std::string value = line.substr(eq + 1);
            if (key == "name") name_ = value;
            else if (key == "left") left_ = value;
            else if (key == "right") right_ = value;
            else if (key == "up") up_ = value;
            else if (key == "down") down_ = value;
            continue;
        }
        grid_.push_back(line);
    }
    while (!grid_.empty() && grid_.back().empty()) grid_.pop_back();

    if (grid_.empty()) {
        error = "Map has no rows";
        return false;
    }

    height_ = static_cast<int>(grid_.size());
    width_ = 0;
    for (const auto& row : grid_) width_ = std::max(width_, static_cast<int>(row.size()));
    // Editors often strip trailing spaces, so pad every row back to full width.
    for (auto& row : grid_) row.resize(width_, tiles::Void);

    for (int ty = 0; ty < height_; ++ty) {
        for (int tx = 0; tx < width_; ++tx) {
            char c = grid_[ty][tx];
            if (isSpawnMarker(c)) {
                spawns_.push_back({c, tx, ty});
                grid_[ty][tx] = tiles::Air;
            }
        }
    }
    return true;
}

bool Room::inside(int tx, int ty) const {
    return tx >= 0 && ty >= 0 && tx < width_ && ty < height_;
}

char Room::at(int tx, int ty) const {
    return inside(tx, ty) ? grid_[ty][tx] : tiles::Void;
}

void Room::clearTile(int tx, int ty) {
    if (inside(tx, ty)) grid_[ty][tx] = tiles::Air;
}

void Room::openSeals() {
    for (auto& row : grid_)
        for (auto& c : row)
            if (c == tiles::Seal) c = tiles::Air;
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
