// Mario Party Superstars on the setup screen (runtime/ui/launcher_game.h; its files: games/mps/setup.py, versions.py)
#include <stddef.h>

#include "ui/launcher_game.h"

const LauncherGame *launcher_game(void) {
    static const char *const more[] = {"0413a570bf2b3aa7741c20559ff7b8fa314adbf9", "1.1.0", NULL};
    static const LauncherGame g = {
        .version = "1.1.1",
        .main_build_id = "2841e26d7fb8aa1783afd4b6c116d4f9fdf7739f",
        .more_versions = more,
        .base_build_id = "0849177680386645",  // (1.0.0, the game without its update)
        .about = "Mario Party Superstars 1.1.1 or 1.1.0, recompiled on your computer from your own game. Nothing of "
                 "the game comes with this program: point it at your dump, and it does the rest.",
        .game_card = "Mario Party Superstars with its update (1.1.1, the one the console downloads, or 1.1.0): a folder "
                     "with its extracted ExeFS and RomFS, extracted with the update applied. "
                     "NSP / XCI files aren't read, so no keys or firmware are needed. The version is checked against "
                     "the known files.",
        .extracted_only = true,
        // (no releases of its own to check for: the setup screen and the menu don't offer the update check)
    };
    return &g;
}
