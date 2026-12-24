// Good Job! on the setup screen (runtime/ui/launcher_game.h; its files: games/goodjob/setup.py, versions.py)
#include <stddef.h>

#include "ui/launcher_game.h"

const LauncherGame *launcher_game(void) {
    static const LauncherGame g = {
        .version = "1.0.0",
        .main_build_id = "951d09eece122a479e355a3da8c85e9b",
        .about = "Good Job! recompiled on your computer from your own game. Nothing of the game comes with this "
                 "program: point it at your dump, and it does the rest.",
#if defined(_WIN32) || defined(__linux__)
        .game_card = "Good Job! (1.0.0, its only version): a .nup or a folder with its extracted ExeFS and RomFS (no "
                     "keys needed), or its NSP or XCI (opened with your console's prod.keys). No firmware is needed. "
                     "The version is checked against the known files.",
        .no_firmware = true,  // (the computer's fonts: hle/pl.c)
#else
        // (hactool, which opens an NSP / XCI, comes with the Windows and Linux packages only: tools/fetch_hactool.sh)
        .game_card = "Good Job! (1.0.0, its only version): a .nup, or a folder with its extracted ExeFS and RomFS. "
                     "NSP / XCI files can't be opened on this system yet, so no keys or firmware are needed. "
                     "The version is checked against the known files.",
        .extracted_only = true,
#endif
        // (no releases of its own to check for yet: the setup screen and the menu don't offer the update check)
    };
    return &g;
}
