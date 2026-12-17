#include "Renderer.h"

#include <clocale>
#include <cstdlib>
#include <cstring>
#include <curses.h>
#ifndef _WIN32
#include <langinfo.h>
#include <wchar.h>
#endif

#include "Character.h"
#include "Room.h"
#include "RoomArt.h"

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
        case Color::Checkpoint:   return {COLOR_YELLOW, COLOR_YELLOW, COLOR_BLACK, true, false};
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
const Glyph DUST{"·", '.'}, SPECK{"'", '\''};
const Glyph DOOR{"+", '+'}, SPIKE{"^", '^'};
const Glyph BOX_TL{"\u250C", '+'}, BOX_TR{"\u2510", '+'}, BOX_BL{"\u2514", '+'}, BOX_BR{"\u2518", '+'};
const Glyph BOX_H{"\u2500", '-'}, BOX_V{"\u2502", '|'};
const Glyph BRIDGE_L{"\u255E", '['}, BRIDGE_R{"\u2561", ']'}, BRIDGE_LINK{"\u2550", '='}, BLOCK{"\u25A0", 'o'};
const Glyph POST_TOP{"\u2565", '|'}, POST_BOTTOM{"\u2568", '|'}, POST{"\u2551", '|'};
const Glyph COLUMN_CAP{"\u2564", 'T'}, COLUMN{"\u2551", '|'};
const Glyph VEIL_A{"\u00A6", '|'}, VEIL_B{":", ':'};
const Glyph CHECKPOINT{"╋", '+'}, DASH_ORB{"\u00BB", '>'}, JUMP_ORB{"Y", 'Y'}, HEART{"\u2665", 'o'};
const Glyph WATER_A{"\u2248", '~'}, WATER_B{"~", '~'}, FUNGUS{"\u2663", '"'}, CRYSTAL{"\u2666", '*'};
const Glyph SEAL{"\u2593", '%'}, DAYLIGHT{"\u263C", '*'};
const Glyph DEBRIS[4] = {{"[", '['}, {"%", '%'}, {"\u00D7", 'x'}, {"[", '['}};

// The mask is N=1, E=2, S=4, W=8. Single-ended runs continue straight
// to the edge of their last tile. A lone block (e.g. over a veil) gets a brace.
Glyph wallGlyph(const Room& room, int x, int y) {
    // All rooms share heavy outlines. Use light strokes for scenery.
    constexpr const char* strokes[16] = {
        // 0    N    E    NE   S    NS   ES   NES  W    NW   EW   NEW  SW   NSW  ESW  NESW
        "╳", "┃", "━", "┗", "┃", "┃", "┏", "┣", "━", "┛", "━", "┻", "┓", "┫", "┳", "╋"
    };
    auto exposed = [&](int px, int py) {
        char tile = room.at(px, py);
        return tile != tiles::Wall && tile != tiles::Void;
    };
    // Join two wall cells only when some part of their shared run faces
    // the room. This avoids drawing ladder rungs across two-cell-thick rock.
    auto link = [&](int dx, int dy) {
        if (room.at(x + dx, y + dy) != tiles::Wall) return false;
        return exposed(x + dy, y - dx) || exposed(x - dy, y + dx) ||
               exposed(x + dx + dy, y + dy - dx) || exposed(x + dx - dy, y + dy + dx);
    };
    const int mask = link(0,-1) | (link(1,0) << 1) | (link(0,1) << 2) | (link(-1,0) << 3);
    return {strokes[mask], '#'};
}

// Detail is always in the background. Keep interactive glyphs exclusive to
// their real tiles. Place ornament in world coordinates so it scrolls as rock does.
Glyph detail(const Room& room, int zone, int x, int y, bool& motif) {
    motif = true;
    const unsigned seed = art::noise(x, y);
    if (zone <= 1) {
        // Roots in the flooded caverns and hanging chains in the mine.
        int length = 2 + art::noise(x, 19) % 5;
        if (art::noise(x, 7) % 5 == 0) {
            for (int d = 1; d <= length; ++d) {
                char over = room.at(x, y-d);
                if (over == tiles::Wall) {
                    if (zone == 1) return d % 2 ? Glyph{"┊",':'} : Glyph{"º",'o'};
                    return d == length ? Glyph{"‚",','} : d % 2 ? Glyph{"╵",':'} : Glyph{"┆",':'};
                }
                if (over != tiles::Air) break;
            }
        }
    } else if (zone == 2) {
        // Recessed arches in the high shaft and along the chapel floor.
        const int centre = y < 34 ? 25 : (x < 15 ? 8 : 27);
        const int dx = std::abs(x - centre);
        const int dy = y - (y < 34 ? 8 : 37);
        const bool left = x < centre;
        if (dy >= 0 && dy < 24 && dx <= 7) {
            if (dy == 0 && dx < 2) return BOX_H;
            if (dy == 0 && dx == 2) return left ? Glyph{"╭",'+'} : Glyph{"╮",'+'};
            if (dy == 1 && dx == 2) return left ? Glyph{"╯",'+'} : Glyph{"╰",'+'};
            if (dy == 1 && dx >= 3 && dx < 6) return BOX_H;
            if (dy == 1 && dx == 6) return left ? Glyph{"╭",'+'} : Glyph{"╮",'+'};
            if (dy == 2 && dx == 6) return left ? Glyph{"╯",'+'} : Glyph{"╰",'+'};
            if (dy == 2 && dx == 7) return left ? Glyph{"╭",'+'} : Glyph{"╮",'+'};
            if (dy >= 3 && dx == 7) return dy == 3 ? Glyph{"╪",'+'} : BOX_V;
            if (dy == 3 && dx == 0) return {"◇",'o'};
            if ((dy == 4 || dy == 2) && dx == 0) return {"┊",':'};
        }
    } else if (zone == 3) {
        // Paired standards flank the arena.
        int dx = std::abs(std::abs(x - 32) - 11), dy = y - 12;
        if (dy >= 0 && dy <= 6 && dx <= 2) {
            if (!dy) return {"─",'-'};
            if (dy == 3 && dx == 0) return {"◇",'o'};
            if (dx == 2 && dy < 5) return {"│",'|'};
            if (dy+dx == 6) return {"·",'.'};
            if (dy+dx < 6) return {"░",':'};
        }
    } else if (seed % 59 == 0) {
        return {"✧", '.'}; // distant stars
    }
    motif = false;
    if (seed % 17 == 0) return SPECK;
    if (seed % 5 == 0) return DUST;
    return DOT;
}

bool wantsRgb() {
#ifndef _WIN32
    auto env = [](const char* key) {
        const char* s = std::getenv(key);
        return std::string(s ? s : "");
    };
    if (env("ABYSS_COLOR") == "indexed") return false;
    if (env("ABYSS_COLOR") == "rgb") return true;
    return env("COLORTERM") == "truecolor" || env("COLORTERM") == "24bit" ||
           env("TERM_PROGRAM") == "vscode";
#else
    return false;
#endif
}

// Indexed terminals reuse a small, fixed set of pairs across room changes.
void themePairs(int zone) {
    if (!has_colors()) return;
    auto pair = [](Color c, short fg, short bg) {
        if (pairFor(c) < COLOR_PAIRS) init_pair(pairFor(c),fg,bg);
    };
    auto p = art::palettes[zone];
    if (COLORS < 256) {
        const short accents[] = {COLOR_CYAN,COLOR_YELLOW,COLOR_BLUE,COLOR_RED,COLOR_MAGENTA};
        pair(Color::Wall,COLOR_BLACK,accents[zone]);
        pair(Color::Floor,accents[zone],COLOR_BLACK);
        return;
    }
    pair(Color::Default,252,16);
    pair(Color::Wall,p.metal256,233);
    if (COLOR_PAIRS > COLOR_COUNT + 4) {
        init_pair(COLOR_COUNT + 1,231,p.stone256);
        init_pair(COLOR_COUNT + 2,p.detail256,233);
        init_pair(COLOR_COUNT + 3,p.metal256,235);
        init_pair(COLOR_COUNT + 4,236,16);
    }
    pair(Color::Floor,238,232);
    pair(Color::Machine,p.metal256,p.stone256);
    pair(Color::MachineFill,p.metal256,p.stone256);
    pair(Color::Column,p.detail256,232);
    pair(Color::DebrisOrange,p.metal256,232);
    pair(Color::DebrisPurple,p.detail256,232);
    pair(Color::Water,81,18);
    pair(Color::Fungus,p.metal256,232);
    pair(Color::Crystal,87,232);
    pair(Color::Checkpoint,221,52);
    pair(Color::Spike,210,52);
    pair(Color::Veil,225,54);
    pair(Color::Seal,215,88);
    pair(Color::Daylight,230,173);
    pair(Color::Player,16,231);
    pair(Color::Boss,203,16);
}

// Foreground/UI colours remain consistent across the five rooms.
art::Ink spriteInk(Color c) {
    switch (c) {
        case Color::Player:     return {0x10132b,0xf5ffff};
        case Color::PlayerHurt: return {0xffffff,0xe62f49};
        case Color::Bat:        return {0xee99ff,-1};
        case Color::Enemy:      return {0xffae54,-1};
        case Color::Boss:       return {0xff7766,-1};
        case Color::BossAlert:  return {0xffea50,-1};
        case Color::Slash:      return {0xffffff,-1};
        case Color::Knife:      return {0x81eeff,-1};
        case Color::Heart:      return {0xff637e,0};
        case Color::HudDim:     return {0x808597,0};
        case Color::Warn:       return {0xffd388,0};
        case Color::Energy:
        case Color::Title:      return {0x76e3ed,0};
        default:                return {0xe6e7f4,0};
    }
}

}  // namespace

// ---------------------------------------------------------------- setup

bool Renderer::init(bool asciiOnly, std::string& error) {
    std::setlocale(LC_ALL, "");                // needed for Unicode symbols
    unicode_ = !asciiOnly && utf8Locale();
#ifndef _WIN32
    knightFits_ = unicode_ && ::wcwidth(L'♞') == 1;
#endif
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
    rgb_ = wantsRgb();
    indexedArea_ = -1;
    if (rgb_) {
        refresh();  // complete curses setup before VT takes over drawing
        screen_.invalidate();
    } else definePairs();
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
        case KEY_RESIZE: screen_.invalidate(); return keys::Resize;
#endif
        default: return (k >= 0 && k < 256) ? k : keys::None;
    }
}

int Renderer::cols() const { return COLS; }
int Renderer::rows() const { return LINES; }

void Renderer::beginFrame() {
    if (rgb_) screen_.begin(cols(),rows());
    else erase();
}

void Renderer::endFrame() {
    if (rgb_) screen_.flush();
    else refresh();
}

// ---------------------------------------------------------------- primitives

void Renderer::drawChar(int x, int y, char ch, Color color, bool bold) {
    if (!onScreen(x, y)) return;
    if (rgb_) {
        if (static_cast<unsigned char>(ch) < 32 || ch == 127) ch = ' ';
        const auto ink = spriteInk(color);
        const char text[] = {ch,0};
        screen_.put(x,y,text,ink.fg,ink.bg,bold);
        return;
    }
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
    if (rgb_) {
        const auto ink = spriteInk(color);
        screen_.put(x,y,g.unicode,ink.fg,ink.bg,bold);
        return;
    }
    attr_t a = attrFor(color, bold);
    attron(a);
    mvaddstr(y, x, g.unicode);   // one multi-byte UTF-8 character
    attroff(a);
}

void Renderer::drawText(int x, int y, const std::string& text, Color color, bool bold) {
    for (size_t i = 0; i < text.size(); ++i) drawChar(x + static_cast<int>(i), y, text[i], color, bold);
}

void Renderer::drawCharacter(int x, int y, const Character& hero, Color state, bool compact) {
    const bool normal = state == Color::Player;
    if (compact) {
        drawGlyph(x, y, {hero.compact, hero.compactAscii}, state, true);
        return;
    }
    for (int row = 0; row < hero.height; ++row) {
        for (int col = 0; col < hero.width; ++col) {
            const char ch = hero.rows[row][col];
            if (ch == ' ') continue;
            const char* symbol = hero.unicode[row][col];
            const char plain[] = {ch, 0};
            Color ink = normal ? (hero.accent(col, row) ? Color::Knife : Color::Slash) : state;
            drawGlyph(x + col - hero.footX, y + row + 1 - hero.height,
                      {symbol ? symbol : plain, ch}, ink, true);
        }
    }
}

void Renderer::drawSprite(int x, int y, const std::vector<std::string>& lines, Color color, bool bold) {
    // The Husk's logical ASCII sprite stays one cell, even during hit flashes.
    // Route the UTF-8 form through drawGlyph instead of drawing its bytes.
    if (knightFits_ && lines.size() == 1 && lines.front() == "g") {
        drawGlyph(x, y, {"♞", 'g'}, color, bold);
        return;
    }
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
// neighbours so they join up into shapes (┌─┐, ╞═══╡, ╤║║), like a roguelike map.
Glyph Renderer::tileGlyph(const Room& room, int tx, int ty, int frame, Color& color, bool& bold) const {
    char c = room.at(tx, ty);
    auto is = [&](int x, int y, char t) { return room.at(x, y) == t; };
    bold = false;

    switch (c) {
        case tiles::Air: color = Color::Floor; return DOT;
        case tiles::Wall: color = Color::Wall; return wallGlyph(room, tx, ty);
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
            // Use one double-line baseline across the span, independent of map X.
            const bool left = is(tx - 1, ty, tiles::Bridge);
            const bool right = is(tx + 1, ty, tiles::Bridge);
            if (left != right) return left ? BRIDGE_R : BRIDGE_L;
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
            if (!u || !d) {
                // A pair of braces just inside each end of a metal platform.
                if (!is(tx-2,ty,tiles::Machine) || !is(tx+2,ty,tiles::Machine))
                    return !u ? Glyph{"╥",'+'} : Glyph{"╨",'+'};
                return BOX_H;
            }
            if (!l || !r) return BOX_V;
            color = Color::MachineFill;                                         // inside: panels
            return (tx + ty) % 2 == 0 ? BLOCK : Glyph{" ", ' '};
        }

        default: return {" ", ' '};   // void rock stays black
    }
}

void Renderer::drawRoom(const Room& room, int ox, int oy, int camX, int camY,
                        int viewW, int viewH, int frame, int playerX, int playerY) {
    const art::Lighting lights(room,playerX,playerY);
    if (!rgb_ && indexedArea_ != lights.zone) {
        indexedArea_ = lights.zone;
        themePairs(indexedArea_);
    }
    for (int vy = 0; vy < viewH; ++vy) {
        for (int vx = 0; vx < viewW; ++vx) {
            int tx = camX + vx, ty = camY + vy;
            if (!room.inside(tx,ty) || !onScreen(ox+vx,oy+vy)) continue;
            char tile = room.at(tx,ty);
            if (tile == tiles::Void) {
                if (rgb_) screen_.put(ox+vx,oy+vy," ",0xe6e7f4,0);
                else if (COLORS >= 256) drawChar(ox+vx,oy+vy,' ',Color::Default);
                continue;
            }
            Color color = Color::Default;
            bool bold = false, motif = false;
            Glyph g = tileGlyph(room, tx, ty, frame, color, bold);
            if (tile == tiles::Air) g = detail(room,lights.zone,tx,ty,motif);
            if (!rgb_) {
                if (COLORS >= 256 && COLOR_PAIRS > COLOR_COUNT + 4 && !motif) {
                    float glow = lights.at(tx,ty).power;
                    int shade = 0;
                    if (tile == tiles::Wall && glow > .42f) shade = 1;
                    if (tile == tiles::Air) {
                        if (glow > .45f) shade = 3;
                        else if (glow > .12f) shade = 2;
                        else if (art::Lighting::exposureAt(tx,ty) < .46f) shade = 4;
                    }
                    if (shade) {
                        attr_t a = COLOR_PAIR(COLOR_COUNT + shade);
                        attron(a);
                        if (unicode_) mvaddstr(oy+vy,ox+vx,g.unicode);
                        else mvaddch(oy+vy,ox+vx,g.ascii);
                        attroff(a);
                        continue;
                    }
                }
                if (motif) color = Color::Column;
                drawGlyph(ox+vx,oy+vy,g,color,bold);
                continue;
            }
            bool top = !tiles::isSolid(room.at(tx,ty-1));
            auto ink = lights.paint(tile,tx,ty,top,motif);
            const char plain[] = {g.ascii,0};
            screen_.put(ox+vx,oy+vy,unicode_ ? g.unicode : plain,ink.fg,ink.bg,bold);
        }
    }

    // A checkpoint is still a single trigger at the bottom centre. Paint the
    // arch before sprites, including anchors just beyond the camera edges.
    static constexpr Glyph gate[3][3] = {
        {{"┏",'+'}, {"━",'-'}, {"┓",'+'}},
        {{"┃",'|'}, {" ",' '}, {"┃",'|'}},
        {{"┛",'+'}, {" ",' '}, {"┗",'+'}}
    };
    for (int y = camY; y < camY + viewH + 2; ++y) {
        for (int x = camX - 1; x <= camX + viewW; ++x) {
            if (room.at(x, y) != tiles::Checkpoint) continue;
            // Keep the compact marker if a custom map lacks space for a gate.
            bool fits = true;
            for (int dy = -2; dy <= 0; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (!dx && !dy) continue;
                    char t = room.at(x + dx, y + dy);
                    if (t != tiles::Air && t != tiles::Debris) fits = false;
                }
            }
            if (!fits) continue;
            for (int row = 0; row < 3; ++row) {
                for (int col = 0; col < 3; ++col) {
                    int vx = x + col - 1 - camX, vy = y + row - 2 - camY;
                    if (vx < 0 || vy < 0 || vx >= viewW || vy >= viewH) continue;
                    const auto& g = gate[row][col];
                    if (rgb_) {
                        auto ink = lights.paint(tiles::Air, camX + vx, camY + vy, false, false);
                        const int bg = art::mix(ink.bg, 0xffbd4f, col == 1 ? .07f : .035f);
                        const char plain[] = {g.ascii, 0};
                        screen_.put(ox + vx, oy + vy, unicode_ ? g.unicode : plain,
                                    row == 2 ? 0xe9a955 : 0xffd16c, bg);
                    } else {
                        drawGlyph(ox + vx, oy + vy, g, Color::Checkpoint);
                    }
                }
            }
        }
    }
}
