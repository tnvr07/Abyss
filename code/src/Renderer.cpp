#include "Renderer.h"

#include <clocale>
#include <cstring>
#include <curses.h>
#ifndef _WIN32
#include <langinfo.h>
#endif

#include "Room.h"

namespace {

// ---------------------------------------------------------------- palette
// Each logical colour has a 256-colour shade, an 8-colour fallback and a background.
struct Style {
    short fg256;
    short fg8;
    short bg;          // -1 = terminal default
    bool bright8;      // on 8-colour terminals, add bold to brighten
    bool dim8;         // on 8-colour terminals, add dim
};

constexpr short ORANGE = 208, GREY = 244, DARK_GREY = 238, LIGHT_GREY = 250, BROWN = 130,
                PURPLE = 135, SKY = 75, CRIMSON = 160, DEEP_BLUE = 27, MOSS = 34, ICE = 51;

Style styleOf(Color c) {
    switch (c) {
        case Color::Wall:         return {246, COLOR_WHITE, -1, false, false};
        case Color::Floor:        return {DARK_GREY, COLOR_BLUE, -1, false, true};
        case Color::Door:         return {ORANGE, COLOR_YELLOW, -1, false, false};
        case Color::Column:       return {BROWN, COLOR_YELLOW, -1, false, true};
        case Color::Machine:      return {LIGHT_GREY, COLOR_WHITE, -1, true, false};
        case Color::MachineFill:  return {GREY, COLOR_WHITE, -1, false, false};
        case Color::DebrisOrange: return {ORANGE, COLOR_YELLOW, -1, false, false};
        case Color::DebrisPurple: return {PURPLE, COLOR_MAGENTA, -1, false, false};
        case Color::Spike:        return {CRIMSON, COLOR_RED, -1, true, false};
        case Color::Veil:         return {PURPLE, COLOR_MAGENTA, -1, true, false};
        case Color::Water:        return {DEEP_BLUE, COLOR_BLUE, -1, true, false};
        case Color::Fungus:       return {MOSS, COLOR_GREEN, -1, false, false};
        case Color::Crystal:      return {ICE, COLOR_CYAN, -1, true, false};
        case Color::Seal:         return {CRIMSON, COLOR_RED, -1, false, false};
        case Color::Daylight:     return {COLOR_BLACK, COLOR_BLACK, COLOR_YELLOW, false, false};
        case Color::Checkpoint:   return {COLOR_BLACK, COLOR_BLACK, COLOR_GREEN, false, false};
        case Color::DashOrb:      return {COLOR_BLACK, COLOR_BLACK, COLOR_CYAN, false, false};
        case Color::JumpOrb:      return {COLOR_BLACK, COLOR_BLACK, COLOR_YELLOW, false, false};
        case Color::Heart:        return {CRIMSON, COLOR_RED, -1, true, false};
        case Color::Player:       return {SKY, COLOR_CYAN, -1, true, false};
        case Color::PlayerHurt:   return {COLOR_RED, COLOR_RED, -1, true, false};
        case Color::Energy:       return {COLOR_CYAN, COLOR_CYAN, -1, true, false};
        case Color::Enemy:        return {ORANGE, COLOR_YELLOW, -1, false, false};
        case Color::Bat:          return {PURPLE, COLOR_MAGENTA, -1, true, false};
        case Color::Boss:         return {CRIMSON, COLOR_RED, -1, true, false};
        case Color::BossAlert:    return {COLOR_YELLOW, COLOR_YELLOW, -1, true, false};
        case Color::Slash:        return {COLOR_WHITE, COLOR_WHITE, -1, true, false};
        case Color::Knife:        return {COLOR_CYAN, COLOR_CYAN, -1, true, false};
        case Color::Hud:          return {COLOR_WHITE, COLOR_WHITE, -1, false, false};
        case Color::HudDim:       return {DARK_GREY, COLOR_BLUE, -1, false, false};
        case Color::Title:        return {COLOR_CYAN, COLOR_CYAN, -1, true, false};
        case Color::Warn:         return {COLOR_YELLOW, COLOR_YELLOW, -1, true, false};
        case Color::Default:
        default:                  return {COLOR_WHITE, COLOR_WHITE, -1, false, false};
    }
}

constexpr int COLOR_COUNT = static_cast<int>(Color::Warn) + 1;

short pairFor(Color c) { return static_cast<short>(static_cast<int>(c) + 1); }

void definePairs() {
    if (!has_colors()) return;
    start_color();
    bool defaultBg = use_default_colors() != ERR;
    bool rich = COLORS >= 256;
    for (int i = 0; i < COLOR_COUNT; ++i) {
        Style s = styleOf(static_cast<Color>(i));
        short bg = (s.bg < 0 && !defaultBg) ? COLOR_BLACK : s.bg;
        init_pair(pairFor(static_cast<Color>(i)), rich ? s.fg256 : s.fg8, bg);
    }
}

attr_t attrFor(Color c, bool bold) {
    attr_t a = COLOR_PAIR(pairFor(c));
    if (bold) a |= A_BOLD;
    if (COLORS < 256) {
        Style s = styleOf(c);
        if (s.bright8) a |= A_BOLD;
        if (s.dim8) a |= A_DIM;
    }
    return a;
}

bool onScreen(int x, int y) {
    // Writing the bottom-right cell scrolls some terminals; skip it.
    return x >= 0 && y >= 0 && x < COLS && y < LINES && !(x == COLS - 1 && y == LINES - 1);
}

bool utf8Locale() {
#ifdef _WIN32
    return false;
#else
    const char* codeset = nl_langinfo(CODESET);
    return codeset && (std::strstr(codeset, "UTF-8") || std::strstr(codeset, "utf8"));
#endif
}

// ---------------------------------------------------------------- symbols
const Glyph DOT{".", '.'};
// Cave outlines: thin lines with rounded corners that trace the edge of the rock.
const Glyph EDGE_H{"\u2500", '-'}, EDGE_V{"\u2502", '|'}, EDGE_DOT{"\u00B7", '+'};
const Glyph EDGE_TL{"\u256D", '+'}, EDGE_TR{"\u256E", '+'}, EDGE_BL{"\u2570", '+'}, EDGE_BR{"\u256F", '+'};
const Glyph EDGE_T_DOWN{"\u252C", '+'}, EDGE_T_UP{"\u2534", '+'}, EDGE_T_RIGHT{"\u251C", '+'}, EDGE_T_LEFT{"\u2524", '+'};
const Glyph EDGE_CROSS{"\u253C", '+'};
const Glyph DOOR{"+", '+'}, SPIKE{"^", '^'};
const Glyph BOX_TL{"\u250C", '+'}, BOX_TR{"\u2510", '+'}, BOX_BL{"\u2514", '+'}, BOX_BR{"\u2518", '+'};
const Glyph BOX_H{"\u2500", '-'}, BOX_V{"\u2502", '|'};
const Glyph BRIDGE_L{"\u255E", '['}, BRIDGE_R{"\u2561", ']'}, BRIDGE_LINK{"\u2550", '='}, BLOCK{"\u25A0", 'o'};
const Glyph POST_TOP{"\u2565", '|'}, POST_BOTTOM{"\u2568", '|'}, POST{"\u2551", '|'};
const Glyph COLUMN_CAP{"\u2564", 'T'}, COLUMN{"\u2551", '|'};
const Glyph VEIL_A{"\u00A6", '|'}, VEIL_B{":", ':'};
const Glyph CHECKPOINT{"\u00CE", 'I'}, DASH_ORB{"\u00BB", '>'}, JUMP_ORB{"Y", 'Y'}, HEART{"\u2665", 'o'};
const Glyph WATER_A{"\u2248", '~'}, WATER_B{"~", '~'}, FUNGUS{"\u2663", '"'}, CRYSTAL{"\u2666", '*'};
const Glyph SEAL{"\u2593", '%'}, DAYLIGHT{"\u263C", '*'};
const Glyph DEBRIS[4] = {{"[", '['}, {"%", '%'}, {"\u00D7", 'x'}, {"[", '['}};

}  // namespace

// ---------------------------------------------------------------- setup

bool Renderer::init(bool asciiOnly, std::string& error) {
    std::setlocale(LC_ALL, "");                // needed for Unicode symbols
    unicode_ = !asciiOnly && utf8Locale();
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

// ---------------------------------------------------------------- primitives

void Renderer::drawChar(int x, int y, char ch, Color color, bool bold) {
    if (!onScreen(x, y)) return;
    attr_t a = attrFor(color, bold);
    attron(a);
    mvaddch(y, x, static_cast<chtype>(static_cast<unsigned char>(ch)));
    attroff(a);
}

void Renderer::drawGlyph(int x, int y, const Glyph& g, Color color, bool bold) {
    if (!unicode_ || std::strlen(g.unicode) == 1) {
        drawChar(x, y, unicode_ ? g.unicode[0] : g.ascii, color, bold);
        return;
    }
    if (!onScreen(x, y)) return;
    attr_t a = attrFor(color, bold);
    attron(a);
    mvaddstr(y, x, g.unicode);   // one multi-byte UTF-8 character
    attroff(a);
}

void Renderer::drawText(int x, int y, const std::string& text, Color color, bool bold) {
    for (size_t i = 0; i < text.size(); ++i) drawChar(x + static_cast<int>(i), y, text[i], color, bold);
}

void Renderer::drawSprite(int x, int y, const std::vector<std::string>& lines, Color color, bool bold) {
    for (size_t row = 0; row < lines.size(); ++row)
        for (size_t col = 0; col < lines[row].size(); ++col)
            if (lines[row][col] != ' ')
                drawChar(x + static_cast<int>(col), y + static_cast<int>(row), lines[row][col], color, bold);
}

void Renderer::drawBox(int x, int y, int w, int h, Color border, bool fill) {
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            bool top = row == 0, bottom = row == h - 1, left = col == 0, right = col == w - 1;
            const Glyph* g = nullptr;
            if (top && left) g = &BOX_TL;
            else if (top && right) g = &BOX_TR;
            else if (bottom && left) g = &BOX_BL;
            else if (bottom && right) g = &BOX_BR;
            else if (top || bottom) g = &BOX_H;
            else if (left || right) g = &BOX_V;
            if (g) drawGlyph(x + col, y + row, *g, border, true);
            else if (fill) drawChar(x + col, y + row, ' ', border, false);   // hide what's behind
        }
    }
}

// ---------------------------------------------------------------- the room

// Picks the symbol for one map tile. Bridges, machines and columns look at their
// neighbours so they join up into shapes (┌─┐, ╞■═■╡, ╤║║), like a roguelike map.
Glyph Renderer::tileGlyph(const Room& room, int tx, int ty, int frame, Color& color, bool& bold) const {
    char c = room.at(tx, ty);
    auto is = [&](int x, int y, char t) { return room.at(x, y) == t; };
    bold = false;

    switch (c) {
        case tiles::Air: color = Color::Floor; return DOT;
        case tiles::Wall: {
            // Join to a neighbouring wall only when both face the same open space, so
            // the line follows the cave's edge instead of branching into solid rock.
            color = Color::Wall;
            auto open = [&](int x, int y) { return room.inside(x, y) && !tiles::isSolid(room.at(x, y)); };
            auto wall = [&](int x, int y) { return room.at(x, y) == tiles::Wall; };
            bool r = wall(tx + 1, ty) && (open(tx, ty - 1) || open(tx + 1, ty - 1) || open(tx, ty + 1) || open(tx + 1, ty + 1));
            bool l = wall(tx - 1, ty) && (open(tx, ty - 1) || open(tx - 1, ty - 1) || open(tx, ty + 1) || open(tx - 1, ty + 1));
            bool d = wall(tx, ty + 1) && (open(tx - 1, ty) || open(tx - 1, ty + 1) || open(tx + 1, ty) || open(tx + 1, ty + 1));
            bool u = wall(tx, ty - 1) && (open(tx - 1, ty) || open(tx - 1, ty - 1) || open(tx + 1, ty) || open(tx + 1, ty - 1));
            int links = u + d + l + r;
            if (links == 4) return EDGE_CROSS;
            if (links == 3) return !u ? EDGE_T_DOWN : !d ? EDGE_T_UP : !l ? EDGE_T_RIGHT : EDGE_T_LEFT;
            if (d && r) return EDGE_TL;
            if (d && l) return EDGE_TR;
            if (u && r) return EDGE_BL;
            if (u && l) return EDGE_BR;
            if (l || r) return EDGE_H;
            if (u || d) return EDGE_V;
            return EDGE_DOT;
        }
        case tiles::Door: color = Color::Door; bold = true; return DOOR;
        case tiles::Spike: color = Color::Spike; return SPIKE;
        case tiles::Veil: color = Color::Veil; return (frame / 4) % 2 ? VEIL_A : VEIL_B;
        case tiles::Checkpoint: color = Color::Checkpoint; return CHECKPOINT;
        case tiles::DashOrb: color = Color::DashOrb; return DASH_ORB;
        case tiles::JumpOrb: color = Color::JumpOrb; bold = true; return JUMP_ORB;
        case tiles::Heart: color = Color::Heart; return HEART;
        case tiles::Water: color = Color::Water; return ((tx + frame / 8) % 3 == 0) ? WATER_B : WATER_A;
        case tiles::Fungus: color = Color::Fungus; return FUNGUS;
        case tiles::Crystal: color = Color::Crystal; return CRYSTAL;
        case tiles::Seal: color = Color::Seal; return SEAL;
        case tiles::Exit: color = Color::Daylight; return DAYLIGHT;

        case tiles::Debris: {
            int pick = (tx * 7 + ty * 13) % 4;
            color = (pick % 2 == 0) ? Color::DebrisOrange : Color::DebrisPurple;
            return DEBRIS[pick];
        }

        case tiles::Column: {
            color = Color::Column;
            if (!is(tx, ty - 1, tiles::Column)) return COLUMN_CAP;
            if (tiles::isSolid(room.at(tx, ty + 1))) {   // the base sits on the floor
                color = Color::Door;
                return BLOCK;
            }
            return COLUMN;
        }

        case tiles::Bridge: {
            color = Color::Machine;
            bool l = is(tx - 1, ty, tiles::Bridge), r = is(tx + 1, ty, tiles::Bridge);
            if (!l) return BRIDGE_L;
            if (!r) return BRIDGE_R;
            if (tx % 2 == 0) {
                color = Color::MachineFill;
                return BLOCK;
            }
            return BRIDGE_LINK;
        }

        case tiles::Machine: {
            color = Color::Machine;
            bool u = is(tx, ty - 1, tiles::Machine), d = is(tx, ty + 1, tiles::Machine);
            bool l = is(tx - 1, ty, tiles::Machine), r = is(tx + 1, ty, tiles::Machine);
            if (!u && !d) return !l ? BRIDGE_L : !r ? BRIDGE_R : BRIDGE_LINK;   // one row high
            if (!l && !r) return !u ? POST_TOP : !d ? POST_BOTTOM : POST;      // one column wide
            if (!u && !l) return BOX_TL;
            if (!u && !r) return BOX_TR;
            if (!d && !l) return BOX_BL;
            if (!d && !r) return BOX_BR;
            if (!u || !d) return BOX_H;
            if (!l || !r) return BOX_V;
            color = Color::MachineFill;                                         // inside: panels
            return (tx + ty) % 2 == 0 ? BLOCK : Glyph{" ", ' '};
        }

        default: return {" ", ' '};   // void rock stays black
    }
}

void Renderer::drawRoom(const Room& room, int ox, int oy, int camX, int camY, int viewW, int viewH, int frame) {
    for (int vy = 0; vy < viewH; ++vy) {
        for (int vx = 0; vx < viewW; ++vx) {
            int tx = camX + vx, ty = camY + vy;
            if (!room.inside(tx, ty)) continue;
            Color color = Color::Default;
            bool bold = false;
            Glyph g = tileGlyph(room, tx, ty, frame, color, bold);
            if (g.ascii != ' ') drawGlyph(ox + vx, oy + vy, g, color, bold);
        }
    }
}
