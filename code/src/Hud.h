#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Enemy.h"
#include "Player.h"
#include "Renderer.h"
#include "Room.h"

// Everything drawn on top of the world: the status bar, the message line,
// the map, the title screen and pop-up panels. It reads the game state but
// never changes it.
class Hud {
public:
    // One line on the map screen (listed from the surface down).
    struct MapRoom {
        std::string label;
        bool visited = false;
        bool current = false;
        bool checkpoint = false;
    };

    // ---- Message line
    void say(const std::string& text, int frames = 120);
    void tick();

    // ---- Drawing
    void drawStatus(Renderer& r, int ox, int width, const Room& room, const Player& player,
                    const std::vector<std::unique_ptr<Enemy>>& enemies) const;
    void drawFooter(Renderer& r, int ox, int y) const;
    void drawMap(Renderer& r, const std::vector<MapRoom>& rooms) const;
    void drawTitle(Renderer& r, int selected, const std::string& continueFrom) const;
    void drawPanel(Renderer& r, const std::vector<std::string>& lines, Color color) const;
    void drawTooSmall(Renderer& r, int minCols, int minRows) const;

private:
    std::string message_;
    int timer_ = 0;
};
