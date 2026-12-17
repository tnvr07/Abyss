#include "Hud.h"

#include <algorithm>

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

void Hud::drawStatus(Renderer& r, int ox, const Room& room, const Player& player,
                     const std::vector<std::unique_ptr<Enemy>>& enemies) const {
    r.drawText(ox, 0, "ABYSS", Color::Title, true);
    r.drawText(ox + 7, 0, room.name(), Color::Hud, true);

    // Right side of the first row: health and energy
    const std::string hpLabel = "HP ", enLabel = "  EN ";
    int width = static_cast<int>(hpLabel.size() + enLabel.size()) + player.maxHp() + player.maxEnergy();
    int x = ox + room.width() - width;
    r.drawText(x, 0, hpLabel, Color::Hud);
    x += static_cast<int>(hpLabel.size());
    for (int i = 0; i < player.maxHp(); ++i) {
        bool full = i < player.hp();
        r.drawChar(x++, 0, full ? 'o' : '.', full ? Color::Heart : Color::HudDim, true);
    }
    r.drawText(x, 0, enLabel, Color::Hud);
    x += static_cast<int>(enLabel.size());
    for (int i = 0; i < player.maxEnergy(); ++i) {
        bool full = i < player.energy();
        r.drawChar(x++, 0, full ? '|' : '.', full ? Color::DashOrb : Color::HudDim, true);
    }

    // Second row: abilities, and a health bar for any enemy that wants one (the boss)
    r.drawText(ox, 1, "[DASH]", player.hasDash() ? Color::DashOrb : Color::HudDim, true);
    r.drawText(ox + 7, 1, "[DOUBLE JUMP]", player.hasDoubleJump() ? Color::JumpOrb : Color::HudDim, true);
    for (const auto& e : enemies) {
        if (!e->showsHealthBar()) continue;
        std::string label = e->healthBarLabel() + " ";
        int bx = ox + room.width() - static_cast<int>(label.size()) - e->maxHp();
        r.drawText(bx, 1, label, Color::Boss, true);
        bx += static_cast<int>(label.size());
        for (int i = 0; i < e->maxHp(); ++i) {
            bool full = i < e->hp();
            r.drawChar(bx++, 1, full ? '#' : '.', full ? Color::Boss : Color::HudDim, true);
        }
    }
}

// ------------------------------------------------------------------ map screen

void Hud::drawMap(Renderer& r, const std::vector<MapRoom>& rooms) const {
    // One box per room, linked left to right. Unvisited rooms stay hidden.
    size_t inner = 3;
    for (const auto& room : rooms) inner = std::max(inner, (room.visited ? room.label.size() : 3) + 2);
    int boxW = static_cast<int>(inner) + 2;
    const int gap = 3;
    int n = static_cast<int>(rooms.size());
    int total = n * boxW + (n - 1) * gap;
    bool horizontal = total + 4 <= r.cols();

    int panelW = horizontal ? total + 4 : boxW + 4;
    int panelH = horizontal ? 10 : n * 4 + 5;
    int px = (r.cols() - panelW) / 2, py = std::max(0, (r.rows() - panelH) / 2);
    r.drawPanel(px, py, panelW, panelH, Color::Hud);
    r.drawText(px + 2, py + 1, "MAP OF THE ABYSS", Color::Title, true);

    for (int i = 0; i < n; ++i) {
        const MapRoom& room = rooms[i];
        int bx = horizontal ? px + 2 + i * (boxW + gap) : px + 2;
        int by = horizontal ? py + 3 : py + 3 + i * 4;
        Color c = room.current ? Color::Player : room.visited ? Color::Hud : Color::HudDim;
        std::string edge = "+" + std::string(boxW - 2, '-') + "+";
        std::string name = " " + (room.visited ? room.label : std::string("???"));
        name.resize(boxW - 2, ' ');
        std::string marks = room.current ? " @ you" : "";
        if (room.checkpoint) marks += " !";
        marks.resize(boxW - 2, ' ');

        r.drawText(bx, by, edge, c, room.current);
        r.drawText(bx, by + 1, "|" + name + "|", c, room.current);
        r.drawText(bx, by + 2, "|" + marks + "|", c, room.current);
        r.drawText(bx, by + 3, edge, c, room.current);
        if (i + 1 < n) {
            if (horizontal) r.drawText(bx + boxW, by + 1, std::string(gap, '-'), Color::Hud);
            else r.drawChar(bx + boxW / 2, by + 4, '|', Color::Hud);
        }
    }
    int legendY = horizontal ? py + 8 : py + panelH - 2;
    r.drawText(px + 2, legendY, "@ you are here   ! last lantern   M or ENTER to close", Color::HudDim, true);
}

// ------------------------------------------------------------------ title and panels

void Hud::drawTitle(Renderer& r, int frame, const std::string& continueFrom) const {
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

    int y = std::max(1, r.rows() / 2 - 8);
    for (const auto& line : logo) center(y++, line, Color::Title, true);
    y++;
    center(y++, "a terminal Metroidvania  -  playable prototype", Color::Hud, false);
    y++;
    center(y++, "A/D or arrows move    SPACE jump    J attack    S+J (air) down strike", Color::HudDim, true);
    center(y++, "K dash    L throw knife    H heal    M map    Q quit", Color::HudDim, true);
    y++;
    if (!continueFrom.empty())
        center(y++, "Save found: continuing from " + continueFrom + "  (run with --new to restart)", Color::Warn, false);
    y++;
    if ((frame / 15) % 2 == 0) center(y, "Press any key to descend", Color::Player, true);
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
