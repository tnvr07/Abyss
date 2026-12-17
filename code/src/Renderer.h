#pragma once

#include <string>
#include <vector>

#include "Entity.h"

class Room;

// Key codes returned by Renderer::pollKey. Printable keys are returned as-is.
namespace keys {
constexpr int None = -1;
constexpr int Left = 1000;
constexpr int Right = 1001;
constexpr int Up = 1002;
constexpr int Down = 1003;
constexpr int Enter = 1004;
constexpr int Escape = 1005;
constexpr int Resize = 1006;
}  // namespace keys

// The only class that talks to the terminal library (ncurses / PDCurses).
// Everything else draws through this interface, so the library can be swapped.
class Renderer {
public:
    bool init(std::string& error);
    void shutdown();

    int pollKey();
    int cols() const;
    int rows() const;

    void beginFrame();   // clear the back buffer
    void endFrame();     // push only the changed cells to the terminal (no flicker)

    void drawRoom(const Room& room, int ox, int oy, int frame);
    void drawSprite(int x, int y, const std::vector<std::string>& lines, Color color, bool bold = true);
    void drawChar(int x, int y, char ch, Color color, bool bold = false);
    void drawText(int x, int y, const std::string& text, Color color, bool bold = false);
    void drawPanel(int x, int y, int w, int h, Color border);

private:
    bool ready_ = false;
};
