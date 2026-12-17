#include <iostream>
#include <string>

#include "Game.h"

#ifndef ABYSS_DATA_DIR
#define ABYSS_DATA_DIR "maps"
#endif

int main(int argc, char** argv) {
    std::string dataDir = ABYSS_DATA_DIR;
    std::string savePath = "abyss_save.txt";
    bool fresh = false;
    bool ascii = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--new") {
            fresh = true;
        } else if (arg == "--ascii") {
            ascii = true;
        } else if (arg == "--data" && i + 1 < argc) {
            dataDir = argv[++i];
        } else if (arg == "--save" && i + 1 < argc) {
            savePath = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Abyss - a terminal Metroidvania (prototype)\n\n"
                         "Usage: abyss [--new] [--ascii] [--data <maps folder>] [--save <file>]\n"
                         "  --new          ignore the save file and start from the beginning\n"
                         "  --ascii        plain ASCII symbols, for terminals without Unicode\n"
                         "  --data <dir>   folder containing room1.txt, room2.txt, ...\n"
                         "  --save <file>  save file to use (default: abyss_save.txt)\n";
            return 0;
        } else {
            std::cerr << "Unknown option: " << arg << " (try --help)\n";
            return 1;
        }
    }

    Game game(dataDir, savePath, fresh, ascii);
    return game.run();
}
