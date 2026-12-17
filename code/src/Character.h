#pragma once

#include <string_view>

// One cell in the ASCII drawing corresponds to one terminal column. Optional
// overrides are whole UTF-8 glyphs, never indexed as individual bytes.
struct Character {
    const char* id;
    const char* name;
    int width, height, footX;
    const char* rows[4];
    const char* unicode[4][5];
    const char* compact;
    char compactAscii;

    bool accent(int x, int y) const {
        const char c = rows[y][x];
        return c == 'o' || c == '2' || c == '*' || c == '>' || (y == 0 && c == '^');
    }
};

namespace roster {
inline constexpr Character choices[] = {
    {"18", "Monk", 3, 3, 1,
     {" o ", "(Y)", "/ \\"}, {}, "Y", 'Y'},
    {"50", "Sentry", 5, 3, 2,
     {" _M_ ", "[2:2]", " / \\ "}, {}, "2", '2'},
    {"68", "Lancer", 4, 4, 1,
     {" ^ ^", "[*]|", "/T\\|", "/ \\ "},
     {{nullptr,"∧",nullptr,"↑"}, {nullptr,"▪",nullptr,"│"}, {"╱","╥","╲","│"}, {"╱",nullptr,"╲"}},
     "↑", '^'},
    {"70", "Dagger", 3, 3, 1,
     {"\\o/", " |>", "/ \\"},
     {{"╲","●","╱"}, {nullptr,"┃","➤"}, {"╱",nullptr,"╲"}},
     "➤", '>'},
    {"82", "Shade", 3, 4, 1,
     {"+-+", "|*|", "/X\\", " : "},
     {{"╭","─","╮"}, {"│","•","│"}, {"╱","╳","╲"}, {nullptr,"░"}},
     "░", ':'}
};
inline constexpr int count = sizeof(choices) / sizeof(choices[0]);

// Slots are a menu convenience. Save stable roster IDs so order can change.
inline int slotFor(std::string_view id) {
    for (int i = 0; i < count; ++i)
        if (id == choices[i].id) return i;
    return 0;
}
} // namespace roster
