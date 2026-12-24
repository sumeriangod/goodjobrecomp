// <exe> --prepare <game> [--keys=<prod.keys>]: the setup screen's work without a window, for a launcher that runs a
// setup step before Play (Recomp Launcher's "prepare": recomplauncher.json at the top of the repo). The game is a .nup
// (unencrypted: no keys), a folder of extracted files, or an NSP / XCI opened with the player's prod.keys (the file
// given, else looked for on this computer: rt_find_prod_keys) and the hactool next to the program. It lays out the
// player's files in the data folder (games/<game>/setup.py with --no-symlinks: the RomFS is hard-linked or copied, so
// Play works without the chosen folder), then builds the game code there. Progress goes to stdout as
// "progress <0..1> <text>"; on failure the reason is printed last and the exit code is 1 (a wrong pick: "wrong-input
// <input id> <reason>", so Recomp Launcher's Easy Setup asks for that file again). A game code library that is already
// current: "progress 1 Already built".
// Finished, it leaves extracted/prepared (removed when it starts): the file Recomp Launcher's "done" names, the same on
// every system (the game code library is .dll, .so or .dylib).
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "game.h"
#include "gamebuild.h"
#include "gamelib.h"
#include "paths.h"
#include "platform.h"
#include "rt.h"
#include "ui/launcher_game.h"

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

static void say(double f, const char *text) {
    printf("progress %.3f %s\n", f, text);
    fflush(stdout);
}

static int fail(const char *what, const char *hint) {
    LOG("[prepare] failed: %s\n", what);
    printf("%s\n", what);
    if (hint && *hint) printf("%s\n", hint);
    fflush(stdout);
    return 1;
}

// The recomplauncher.json input a setup.py error code blames, or NULL when it isn't the player's pick (no disk space,
// a broken download, hactool crashing)
static const char *wrong_input(const char *code) {
    char k[40];
    snprintf(k, sizeof k, " %s ", code);
    if (strstr(" NO_KEYS KEYS HACTOOL DECRYPT ", k)) return "keys";
    if (strstr(" MISSING NOT_NSO WRONG_VERSION BAD_HASH NOT_CONTAINER TRUNCATED INCOMPLETE PERSONAL_TICKET NOT_THE_GAME "
               "NO_BASE COMPRESSED NOT_FOUND NO_EXEFS NO_ROMFS ROMFS_SMALL ROMFS_VERSION ", k))
        return "game";
    return NULL;
}

// setup.py, its "@" lines turned into progress lines (0..0.1); the error it gives, if any, in err ("what\thint")
static int run_setup(const char *python, const char *script, const char *game, const char *keys, const char *hactool,
                     const char *log, char *err, size_t n) {
    char exe[1100];
    const char *argv[14] = {python, script, "--source", game, "--out", "extracted", "--no-symlinks"};
    int a = 7;
    if (keys && *keys) argv[a++] = "--keys", argv[a++] = keys;
    if (hactool && *hactool) argv[a++] = "--hactool", argv[a++] = hactool;
    if (plat_exe_path(exe, sizeof exe)) argv[a++] = "--unzstd", argv[a++] = exe;  // (a .nup's files: runtime/unzstd.c)
    argv[a] = NULL;
    PlatProc p = plat_spawn(argv, log, false);
    if (!p) return -1;
    char step[256] = "Checking your game files", line[1024];
    double at = 0;  // (a new step keeps the progress so far)
    long seen = 0;
    int rc;
    do {
        rc = plat_proc_wait(p, false);
        FILE *f = fopen(log, "rb");
        if (f && fseek(f, seen, SEEK_SET) == 0) {
            while (fgets(line, sizeof line, f) && strchr(line, '\n')) {  // (whole lines only: the rest comes next time)
                seen = ftell(f);
                line[strcspn(line, "\r\n")] = 0;
                if (!strncmp(line, "@step ", 6)) snprintf(step, sizeof step, "%s", line + 6), say(at, step);
                else if (!strncmp(line, "@progress ", 10)) at = 0.1 * atof(line + 10), say(at, step);
                else if (!strncmp(line, "@error ", 7)) snprintf(err, n, "%s", line + 7);
            }
        }
        if (f) fclose(f);
        if (rc < 0) plat_sleep_until_ns(plat_now_ns() + 100000000ull);
    } while (rc < 0);
    return rc;
}

static void build_progress(double f, const char *step) {
    static int last = -1;
    static const char *last_step;
    int permille = (int)(f * 1000);
    if (step == last_step && permille < last + 5) return;  // (every half percent, or a new step)
    last = permille, last_step = step;
    say(0.1 + 0.9 * f, step);
}

#define PREPARED "extracted" SEP "prepared"

static int finished(const char *text) {
    FILE *f = fopen(PREPARED, "w");
    if (!f || fputs("prepared\n", f) < 0 || fclose(f) != 0)
        return fail("The data folder can't be written to.", "Free some disk space, then try again.");
    say(1, text);
    return 0;
}

static bool ends_with_ci(const char *s, const char *end) {
    size_t a = strlen(s), b = strlen(end);
    return a >= b && !SDL_strcasecmp(s + a - b, end);
}

int prepare_cli(const char *game, const char *keys) {
    char python[1100], script[1100], log[1200], err[1024] = "", found[1100], hactool[1100] = "";
    if (!gamebuild_python(python, sizeof python) ||
        !rt_resource("tools" SEP "games" SEP GAME_ID SEP "setup.py", "games/" GAME_ID "/setup.py", script, sizeof script))
        return fail("The setup tools aren't there.", "Download " GAME_TITLE " again and unpack all of it.");
    mkdir("logs", 0755);  // (the data folder is the working directory: rt_paths_init)
    snprintf(log, sizeof log, "logs" SEP "setup.log");
    LOG("[prepare] setting up the game files from %s\n", game);
    remove(PREPARED);  // (a run cut short never looks finished)
    if (ends_with_ci(game, ".nsp") || ends_with_ci(game, ".xci")) {  // (setup.py says what's missing, if anything)
        if (launcher_game()->extracted_only)  // (no hactool on this system: games/<game>/launcher_game.c)
            return fail("NSP / XCI files can't be opened on this system yet.",
                        "Choose a .nup, or a folder with the game's extracted ExeFS and RomFS, instead.");
        if (!rt_resource("hactool" SEP "hactool" PLAT_EXE_SUFFIX, NULL, hactool, sizeof hactool)) hactool[0] = 0;
        if (!keys[0] && rt_find_prod_keys(&game, 1, found, sizeof found)) keys = found;
        LOG("[prepare] prod.keys: %s\n", keys[0] ? keys : "none");
    }
    say(0, "Checking your game files");
    int rc = run_setup(python, script, game, keys, hactool, log, err, sizeof err);
    if (rc != 0 || err[0]) {
        char *tab = strchr(err, '\t'), *hint = tab ? strchr(tab + 1, '\t') : NULL;  // "<code>\t<what>\t<what to do>"
        if (hint) *hint++ = 0;
        const char *input = tab ? (*tab = 0, wrong_input(err)) : NULL;
        if (input) {
            LOG("[prepare] failed: %s (%s: %s)\n", tab + 1, input, err);
            printf("wrong-input %s %s. %s\n", input, tab + 1, hint ? hint : "");
            fflush(stdout);
            return 1;
        }
        return fail(tab ? tab + 1 : rc < 0 ? "The setup tool didn't start." : "Setting up the game files failed.",
                    hint ? hint : "The log (logs" SEP "setup.log in the data folder) has the details.");
    }
    if (gamelib_present("extracted")) return finished("Already built");
    if (!gamebuild_available())
        return fail("The recompiler isn't there.", "Download " GAME_TITLE " again and unpack all of it (zig, tools, python).");
    // (as the setup screen: a compiler takes up to ~1 GB, the generators meanwhile ~4 GB together)
    int cores = SDL_GetNumLogicalCPUCores(), ram_gb = SDL_GetSystemRAM() / 1024, jobs = cores < ram_gb - 6 ? cores : ram_gb - 6;
    GameBuildOpts o = {build_progress, jobs > 1 ? jobs : 1};
    char why[512] = "";
    LOG("[prepare] recompiling the game code (%d jobs)\n", o.jobs);
    if (!gamebuild_run("extracted", &o, why, sizeof why)) {
        char what[600];
        snprintf(what, sizeof what, "The game code didn't build: %s", why);
        return fail(what, "Make sure there are about 4 GB of disk space and 4 GB of memory free, then try again.");
    }
    return finished("Done");
}
