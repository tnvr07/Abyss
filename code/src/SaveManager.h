#pragma once

#include <set>
#include <string>

// Everything that survives death and quitting. Written at checkpoints.
struct Progress {
    std::string checkpointRoom = "room1";
    int checkpointX = -1, checkpointY = -1;
    bool hasDash = false;
    bool hasDoubleJump = false;
    int maxHp = 5;
    bool bossDefeated = false;
    std::string characterId = "18";
    std::set<std::string> collected;   // pickup ids, "room:x:y"
    std::set<std::string> visited;     // room ids, for the map
};

// Reads and writes progress as a plain key=value text file (no database).
class SaveManager {
public:
    explicit SaveManager(std::string path) : path_(std::move(path)) {}
    bool load(Progress& out) const;
    bool save(const Progress& p) const;
    const std::string& path() const { return path_; }

private:
    std::string path_;
};
