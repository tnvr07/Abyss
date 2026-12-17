#pragma once

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

// Optional VT true colour output. Curses still owns input, terminal modes and
// size. Only this buffer writes a frame in RGB mode. No palette redefinition.
class RgbScreen {
public:
    void begin(int width, int height) {
        if (width != stride_ || height != rows_) {
            stride_ = width;
            rows_ = height;
            previous_.assign(width * height, {});
            current_ = previous_;
            clear_ = true;
        }
        std::fill(current_.begin(), current_.end(), Cell{});
    }

    void invalidate() { clear_ = true; }

    void put(int x, int y, const char* text, int fg, int bg, bool bold = false) {
        if (x < 0 || y < 0 || x >= stride_ || y >= rows_) return;
        auto& cell = current_[y * stride_ + x];
        cell.symbol = text;
        cell.fg = fg;
        if (bg >= 0) cell.bg = bg;  // sprites can keep the underlying glow
        cell.bold = bold;
    }

    void flush() {
        std::string output;
        if (clear_) output = "\033[0m\033[2J";
        int next = -1, fg = -1, bg = -1;
        bool bold = false;
        for (int i = 0; i < static_cast<int>(current_.size()); ++i) {
            const auto& c = current_[i];
            if (clear_ ? c == Cell{} : c == previous_[i]) continue;
            if (i != next || i % stride_ == 0)
                output += "\033[" + std::to_string(i / stride_ + 1) + ";" + std::to_string(i % stride_ + 1) + "H";
            if (c.bold != bold) output += c.bold ? "\033[1m" : "\033[22m";
            if (fg != c.fg) output += colour(38, c.fg);
            if (bg != c.bg) output += colour(48, c.bg);
            output += c.symbol;
            next = i + 1;
            fg = c.fg;
            bg = c.bg;
            bold = c.bold;
        }
        if (!output.empty()) {
            output += "\033[0m";
            std::fwrite(output.data(), 1, output.size(), stdout);
            std::fflush(stdout);
        }
        previous_.swap(current_);
        clear_ = false;
    }

private:
    struct Cell {
        std::string symbol = " ";
        int fg = 0, bg = 0;
        bool bold = false;
        bool operator==(const Cell& b) const {
            return fg == b.fg && bg == b.bg && bold == b.bold && symbol == b.symbol;
        }
    };
    static std::string colour(int code, int rgb) {
        return "\033[" + std::to_string(code) + ";2;" + std::to_string(rgb >> 16) + ";" +
               std::to_string((rgb >> 8) & 255) + ";" + std::to_string(rgb & 255) + "m";
    }
    int stride_ = 0, rows_ = 0;
    bool clear_ = true;
    std::vector<Cell> previous_, current_;
};
