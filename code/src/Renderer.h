#pragma once

#include <string>
#include <vector>

#include "Entity.h"
#include "RgbScreen.h"

class Room;
struct Character;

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

// A symbol with a Unicode form and a plain-ASCII fallback for terminals
// that can't show Unicode (or when the game runs with --ascii).
struct Glyph {
    const char* unicode;
    char ascii;
};

// The only class that talks to the terminal library (ncurses / PDCurses).
// Everything else draws through this interface, so the library can be swapped.
class Renderer {
public:
    bool init(bool asciiOnly, std::string& error);
    void shutdown();

    int pollKey();
    int cols() const;
    int rows() const;
    bool unicode() const { return unicode_; }

    void beginFrame();   // clear the back buffer
    void endFrame();     // push only the changed cells to the terminal (no flicker)

    // Draws the part of the room inside the camera's view (viewW x viewH tiles
    // starting at camX, camY) with its top-left corner at screen cell (ox, oy).
    void drawRoom(const Room& room, int ox, int oy, int camX, int camY, int viewW, int viewH, int frame,
                  int playerX = -1, int playerY = -1);
    // Coordinates refer to the player's one-cell contact point at the feet.
    void drawCharacter(int x, int y, const Character& hero, Color state, bool compact = false);
    void drawSprite(int x, int y, const std::vector<std::string>& lines, Color color, bool bold = true);
    void drawChar(int x, int y, char ch, Color color, bool bold = false);
    void drawGlyph(int x, int y, const Glyph& g, Color color, bool bold = false);
    void drawText(int x, int y, const std::string& text, Color color, bool bold = false);
    void drawBox(int x, int y, int w, int h, Color border, bool fill);
    void drawPanel(int x, int y, int w, int h, Color border) { drawBox(x, y, w, h, border, true); }

private:
    Glyph tileGlyph(const Room& room, int tx, int ty, int frame, Color& color, bool& bold) const;

    RgbScreen screen_;
    bool rgb_ = false;
    int indexedArea_ = -1;
    bool ready_ = false;
    bool unicode_ = false;
    bool knightFits_ = false;
};
