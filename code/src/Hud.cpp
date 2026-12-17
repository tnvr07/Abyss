#include "Hud.h"

#include <algorithm>

namespace {
const Glyph HEART{"\u2665", 'o'}, PIP{"\u25A0", '|'}, EMPTY{"\u00B7", '.'}, LINK_V{"\u2502", '|'};
}  // namespace

// ------------------------------------------------------------------ message line

void Hud::say(const std::string& text, int frames) {
    message_ = text;
    timer_ = frames;
}

void Hud::tick() {
    if (timer_ > 0) --timer_;
}

void Hud::drawFooter(Renderer& r, int ox, int y) const {
    if (timer_ > 0) r.drawText(ox, y, message_, Color::Warn, true);
    r.drawText(ox, y + 1, "A/D move  SPC jump  J attack  K dash  L knife  H heal  M map  Q quit",
               Color::HudDim, true);
}

// ------------------------------------------------------------------ status bar

void Hud::drawStatus(Renderer& r, int ox, int width, const Room& room, const Player& player,
                     const std::vector<std::unique_ptr<Enemy>>& enemies) const {
    r.drawText(ox, 0, "ABYSS", Color::Title, true);
    r.drawText(ox + 7, 0, room.name(), Color::Hud, true);

    // Right side of the first row: health and energy
    const std::string hpLabel = "HP ", enLabel = "  EN ";
    int barsWidth = static_cast<int>(hpLabel.size() + enLabel.size()) + player.maxHp() + player.maxEnergy();
    int x = ox + width - barsWidth;
    r.drawText(x, 0, hpLabel, Color::Hud);
    x += static_cast<int>(hpLabel.size());
    for (int i = 0; i < player.maxHp(); ++i) {
        bool full = i < player.hp();
        r.drawGlyph(x++, 0, full ? HEART : EMPTY, full ? Color::Heart : Color::HudDim, true);
    }
    r.drawText(x, 0, enLabel, Color::Hud);
    x += static_cast<int>(enLabel.size());
    for (int i = 0; i < player.maxEnergy(); ++i) {
        bool full = i < player.energy();
        r.drawGlyph(x++, 0, full ? PIP : EMPTY, full ? Color::Energy : Color::HudDim, true);
    }

    // Second row: abilities, and a health bar for any enemy that wants one (the boss)
    r.drawText(ox, 1, "[DASH]", player.hasDash() ? Color::Energy : Color::HudDim, true);
    r.drawText(ox + 7, 1, "[DOUBLE JUMP]", player.hasDoubleJump() ? Color::Warn : Color::HudDim, true);
    for (const auto& e : enemies) {
        if (!e->showsHealthBar()) continue;
        std::string label = e->healthBarLabel() + " ";
        int bx = ox + width - static_cast<int>(label.size()) - e->maxHp();
        r.drawText(bx, 1, label, Color::Boss, true);
        bx += static_cast<int>(label.size());
        for (int i = 0; i < e->maxHp(); ++i) {
            bool full = i < e->hp();
            r.drawGlyph(bx++, 1, full ? PIP : EMPTY, full ? Color::Boss : Color::HudDim, true);
        }
    }
}

// ------------------------------------------------------------------ map screen

void Hud::drawMap(Renderer& r, const std::vector<MapRoom>& rooms) const {
    // The Abyss as a column of areas, surface at the top. Unvisited areas stay hidden.
    const std::string title = "MAP OF THE ABYSS";
    size_t nameW = 3;
    for (const auto& room : rooms) nameW = std::max(nameW, room.label.size());
    int n = static_cast<int>(rooms.size());
    int panelW = std::max(static_cast<int>(title.size()), static_cast<int>(nameW) + 22) + 6;
    int panelH = 2 * n - 1 + 8;
    int px = (r.cols() - panelW) / 2, py = std::max(0, (r.rows() - panelH) / 2);
    r.drawPanel(px, py, panelW, panelH, Color::Hud);
    r.drawText(px + 3, py + 1, title, Color::Title, true);
    r.drawText(px + 3, py + 3, "surface", Color::Warn, true);

    for (int i = 0; i < n; ++i) {
        const MapRoom& room = rooms[i];
        int y = py + 4 + 2 * i;
        Color c = room.current ? Color::Player : room.visited ? Color::Hud : Color::HudDim;
        r.drawGlyph(px + 4, y, room.current ? Glyph{"\u25C6", '@'} : Glyph{"\u25C7", 'o'}, c, true);
        r.drawText(px + 6, y, room.visited ? room.label : "???", c, room.current);
        std::string marks = room.current ? "you" : "";
        if (room.checkpoint) marks += marks.empty() ? "! gate" : "  ! gate";
        r.drawText(px + 8 + static_cast<int>(nameW), y, marks, c, room.current);
        if (i + 1 < n) r.drawGlyph(px + 4, y + 1, LINK_V, Color::HudDim);
    }
    r.drawText(px + 3, py + panelH - 3, "the deep", Color::HudDim, true);
    r.drawText(px + 3, py + panelH - 2, "M or ENTER to close", Color::HudDim, true);
}

// ------------------------------------------------------------------ title and panels

void Hud::drawTitle(Renderer& r, int selected, const std::string& continueFrom) const {
    static const std::vector<std::string> logo = {
        "    _    ____  __   __ ____  ____ ",
        "   / \\  | __ ) \\ \\ / // ___|/ ___|",
        "  / _ \\ |  _ \\  \\ V / \\___ \\\\___ \\",
        " / ___ \\| |_) |  | |   ___) |___) |",
        "/_/   \\_\\____/   |_|  |____/|____/ ",
    };
    int cx = r.cols() / 2;
    auto center = [&](int row, const std::string& s, Color c, bool bold) {
        r.drawText(cx - static_cast<int>(s.size()) / 2, row, s, c, bold);
    };

    int y = (r.rows() - 22) / 2;
    for (const auto& line : logo) center(y++, line, Color::Title, true);
    center(y + 1, "C H O O S E   Y O U R   C H A R A C T E R", Color::Hud, true);

    // Five 11-column portraits fit side by side even at the 66-column minimum.
    const int top = y + 3;
    for (int i = 0; i < roster::count; ++i) {
        const Character& hero = roster::choices[i];
        const int x = cx + (i - roster::count / 2) * 13;
        const bool active = i == selected;
        const Color border = active ? Color::Warn : Color::HudDim;
        r.drawBox(x - 5, top, 11, 8, border, false);
        r.drawText(x - 1, top, " " + std::to_string(i + 1) + " ", border, true);
        r.drawText(x - 1, top + 1, std::string("#") + hero.id, active ? Color::Warn : Color::HudDim);
        r.drawCharacter(x, top + 5, hero, Color::Player);
        const std::string name = hero.name;
        r.drawText(x - static_cast<int>(name.size()) / 2, top + 6, name,
                   active ? Color::Warn : Color::Hud, active);
        if (active) r.drawGlyph(x, top + 7, {"◆", '*'}, Color::Warn, true);
    }
    center(top + 9, continueFrom.empty() ? "New descent" : "Continue from " + continueFrom,
           Color::Title, true);
    center(top + 10, "1-5 select    A/D or arrows browse    ENTER play    Q quit", Color::Hud, true);
    center(top + 12, "SPACE jump   J attack   K dash   L knife   H heal   M map", Color::HudDim, false);
    center(top + 13, continueFrom.empty() ? "S + J in the air for a downward strike"
                                         : "Use --new to start a fresh descent", Color::HudDim, false);
}

void Hud::drawPanel(Renderer& r, const std::vector<std::string>& lines, Color color) const {
    size_t w = 0;
    for (const auto& l : lines) w = std::max(w, l.size());
    int panelW = static_cast<int>(w) + 6, panelH = static_cast<int>(lines.size()) + 4;
    int px = (r.cols() - panelW) / 2, py = (r.rows() - panelH) / 2;
    r.drawPanel(px, py, panelW, panelH, color);
    for (size_t i = 0; i < lines.size(); ++i) {
        int lx = px + (panelW - static_cast<int>(lines[i].size())) / 2;
        r.drawText(lx, py + 2 + static_cast<int>(i), lines[i], i == 0 ? color : Color::Hud, i == 0);
    }
}

void Hud::drawTooSmall(Renderer& r, int minCols, int minRows) const {
    r.drawText(0, 0, "Abyss needs a terminal of at least " + std::to_string(minCols) + " x " +
                         std::to_string(minRows) + ".", Color::Warn, true);
    r.drawText(0, 1, "Please enlarge this window (80 x 24 is ideal). Q quits.", Color::Hud);
}
