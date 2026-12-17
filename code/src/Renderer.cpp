#include "Renderer.h"

#include <curses.h>

#include "Room.h"

namespace {

short pairFor(Color c) { return static_cast<short>(static_cast<int>(c) + 1); }

void definePairs() {
    if (!has_colors()) return;
    start_color();
    short bg = -1;
    if (use_default_colors() == ERR) bg = COLOR_BLACK;

    auto def = [&](Color c, short fg) { init_pair(pairFor(c), fg, bg); };
    def(Color::Default, COLOR_WHITE);
    def(Color::Wall, COLOR_BLUE);
    def(Color::Platform, COLOR_YELLOW);
    def(Color::Player, COLOR_WHITE);
    def(Color::PlayerHurt, COLOR_RED);
    def(Color::Enemy, COLOR_RED);
    def(Color::Bat, COLOR_MAGENTA);
    def(Color::Boss, COLOR_RED);
    def(Color::BossAlert, COLOR_YELLOW);
    def(Color::Spike, COLOR_RED);
    def(Color::Veil, COLOR_MAGENTA);
    def(Color::Checkpoint, COLOR_YELLOW);
    def(Color::Heart, COLOR_RED);
    def(Color::DashOrb, COLOR_CYAN);
    def(Color::JumpOrb, COLOR_GREEN);
    def(Color::Hud, COLOR_WHITE);
    def(Color::HudDim, COLOR_BLUE);
    def(Color::Slash, COLOR_WHITE);
    def(Color::Knife, COLOR_CYAN);
    def(Color::Title, COLOR_CYAN);
    def(Color::Warn, COLOR_YELLOW);
}

void put(int x, int y, char ch, Color color, bool bold) {
    if (x < 0 || y < 0 || x >= COLS || y >= LINES) return;
    // Writing the bottom-right cell scrolls some terminals; skip it.
    if (x == COLS - 1 && y == LINES - 1) return;
    attr_t a = COLOR_PAIR(pairFor(color)) | (bold ? A_BOLD : A_NORMAL);
    attron(a);
    mvaddch(y, x, static_cast<chtype>(static_cast<unsigned char>(ch)));
    attroff(a);
}

}  // namespace

bool Renderer::init(std::string& error) {
    if (!initscr()) {
        error = "Could not initialise the terminal.";
        return false;
    }
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);   // getch() returns immediately: input never freezes the loop
    curs_set(0);
#ifdef NCURSES_VERSION
    set_escdelay(25);
#endif
    definePairs();
    ready_ = true;
    return true;
}

void Renderer::shutdown() {
    if (ready_) endwin();
    ready_ = false;
}

int Renderer::pollKey() {
    int k = getch();
    switch (k) {
        case ERR: return keys::None;
        case KEY_LEFT: return keys::Left;
        case KEY_RIGHT: return keys::Right;
        case KEY_UP: return keys::Up;
        case KEY_DOWN: return keys::Down;
        case KEY_ENTER: return keys::Enter;
        case 27: return keys::Escape;
#ifdef KEY_RESIZE
        case KEY_RESIZE: return keys::Resize;
#endif
        default: return (k >= 0 && k < 256) ? k : keys::None;
    }
}

int Renderer::cols() const { return COLS; }
int Renderer::rows() const { return LINES; }

void Renderer::beginFrame() { erase(); }

void Renderer::endFrame() { refresh(); }

void Renderer::drawRoom(const Room& room, int ox, int oy, int frame) {
    for (int ty = 0; ty < room.height(); ++ty) {
        for (int tx = 0; tx < room.width(); ++tx) {
            char c = room.at(tx, ty);
            int sx = ox + tx, sy = oy + ty;
            switch (c) {
                case tiles::Wall: put(sx, sy, '#', Color::Wall, false); break;
                case tiles::Platform: put(sx, sy, '=', Color::Platform, false); break;
                case tiles::Spike: put(sx, sy, '^', Color::Spike, true); break;
                case tiles::Veil: put(sx, sy, (frame / 4) % 2 ? '|' : ':', Color::Veil, true); break;
                case tiles::Checkpoint: put(sx, sy, '!', Color::Checkpoint, true); break;
                case tiles::DashOrb: put(sx, sy, (frame / 6) % 2 ? '*' : 'o', Color::DashOrb, true); break;
                case tiles::JumpOrb: put(sx, sy, (frame / 6) % 2 ? '*' : 'o', Color::JumpOrb, true); break;
                case tiles::Heart: put(sx, sy, '+', Color::Heart, true); break;
                default: break;
            }
        }
    }
}

void Renderer::drawSprite(int x, int y, const std::vector<std::string>& lines, Color color, bool bold) {
    for (size_t row = 0; row < lines.size(); ++row)
        for (size_t col = 0; col < lines[row].size(); ++col)
            if (lines[row][col] != ' ')
                put(x + static_cast<int>(col), y + static_cast<int>(row), lines[row][col], color, bold);
}

void Renderer::drawChar(int x, int y, char ch, Color color, bool bold) { put(x, y, ch, color, bold); }

void Renderer::drawText(int x, int y, const std::string& text, Color color, bool bold) {
    for (size_t i = 0; i < text.size(); ++i) put(x + static_cast<int>(i), y, text[i], color, bold);
}

void Renderer::drawPanel(int x, int y, int w, int h, Color border) {
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            bool top = row == 0, bottom = row == h - 1, side = col == 0 || col == w - 1;
            char ch = ' ';
            if ((top || bottom) && side) ch = '+';
            else if (top || bottom) ch = '-';
            else if (side) ch = '|';
            // Spaces are written too, so the panel hides whatever is behind it.
            put(x + col, y + row, ch, border, true);
        }
    }
}
