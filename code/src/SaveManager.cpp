#include "SaveManager.h"

#include <fstream>
#include <sstream>

namespace {
std::string join(const std::set<std::string>& items) {
    std::string out;
    for (const auto& s : items) {
        if (!out.empty()) out += ',';
        out += s;
    }
    return out;
}

std::set<std::string> split(const std::string& text) {
    std::set<std::string> out;
    std::stringstream ss(text);
    std::string item;
    while (std::getline(ss, item, ','))
        if (!item.empty()) out.insert(item);
    return out;
}
}  // namespace

bool SaveManager::load(Progress& out) const {
    std::ifstream in(path_);
    if (!in) return false;

    Progress p;
    std::string line;
    try {
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = line.substr(0, eq), value = line.substr(eq + 1);
            if (key == "room") p.checkpointRoom = value;
            else if (key == "x") p.checkpointX = std::stoi(value);
            else if (key == "y") p.checkpointY = std::stoi(value);
            else if (key == "character") p.characterId = value;
            else if (key == "dash") p.hasDash = value == "1";
            else if (key == "double_jump") p.hasDoubleJump = value == "1";
            else if (key == "max_hp") p.maxHp = std::stoi(value);
            else if (key == "boss_defeated") p.bossDefeated = value == "1";
            else if (key == "collected") p.collected = split(value);
            else if (key == "visited") p.visited = split(value);
        }
    } catch (...) {
        return false;   // corrupt save: caller starts a new game
    }
    if (p.checkpointX < 0 || p.checkpointY < 0) return false;
    out = p;
    return true;
}

bool SaveManager::save(const Progress& p) const {
    std::ofstream outFile(path_);
    if (!outFile) return false;
    outFile << "# Abyss save file - plain text, safe to delete to start over\n"
            << "room=" << p.checkpointRoom << '\n'
            << "x=" << p.checkpointX << '\n'
            << "y=" << p.checkpointY << '\n'
            << "character=" << p.characterId << '\n'
            << "dash=" << (p.hasDash ? 1 : 0) << '\n'
            << "double_jump=" << (p.hasDoubleJump ? 1 : 0) << '\n'
            << "max_hp=" << p.maxHp << '\n'
            << "boss_defeated=" << (p.bossDefeated ? 1 : 0) << '\n'
            << "collected=" << join(p.collected) << '\n'
            << "visited=" << join(p.visited) << '\n';
    return static_cast<bool>(outFile);
}
