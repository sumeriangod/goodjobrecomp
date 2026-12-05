#include "settings.h"
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>  // (host_language)
#endif

#include "hle.h"
#include "input_bind.h"

#define SETTINGS_FILE settings_file()

// LARECOMP_SETTINGS=<path>: another settings file (test runs never touch the player's larecomp.ini)
static const char *settings_file(void) {
    const char *e = getenv("LARECOMP_SETTINGS");
    return e && *e ? e : GAME_SETTINGS;
}

Settings g_settings = {
    .aspect = ASPECT_UNLOCKED,
    .fullscreen = false,
    .volume = 1.0f,
    .reverb = true,
    .movie_audio = true,
    .skip_intro = false,
    .show_fps = false,
    .show_memory = false,
    .inv_keys = true,
    .tracker = true,
    .chaos_letters = CHAOS_LETTERS_MAP,
    .diff_damage = 1.0f,
    .upscaler = UPSCALE_SHARP,  // (MetalFX on macOS, AMD FSR 1 on Windows)
    .frame_gen = FRAMEGEN_OFF,
};

const char *const g_theme_names[N_THEMES] = {"Default", "NES"};

// The game's own text languages: Good Job! carries these per region (romfs Data/StreamingAssets/Localization:
// US/USen|USes|USfr, EU/EUen|EUde|EUes|EUfr|EUit|EUnl, JP/JPja, KR/KRko, CN/CNzh, TW/TWzh), and the game picks one from
// the system language it reads back (nn::oe::GetDesiredLanguage, runtime/services/am.c), as it does on the console.
// Codes as the Switch reports them. (No Portuguese or Russian: the game has neither)
const char *const g_language_codes[N_LANGUAGES] = {"auto", "ja", "en-US", "es", "es-419", "fr", "fr-CA", "de", "it",
                                                   "nl", "ko", "zh-CN", "zh-TW"};
const char *const g_language_names[N_LANGUAGES] = {"Auto", "Japanese", "English", "Spanish (Spain)",
                                                   "Spanish (Latin America)", "French (France)", "French (Canada)",
                                                   "German", "Italian", "Dutch", "Korean", "Chinese (Simplified)",
                                                   "Chinese (Traditional)"};

// A locale name ("it-IT", "es_MX.UTF-8", "zh-Hant-TW") as one of the game's languages; en-US when it is none of them
static const char *language_of_locale(const char *e) {
    char l[8] = {0};
    size_t n = 0;
    for (const char *p = e; *p && *p != '.' && *p != '@' && *p != '_' && *p != '-' && n < sizeof l - 1; p++) l[n++] = *p;
    const char *region = e[n] == '_' || e[n] == '-' ? e + n + 1 : "";
    static const char *const same[] = {"ja", "ko", "nl", "de", "it"};
    for (size_t i = 0; i < sizeof same / sizeof *same; i++)
        if (!strcmp(l, same[i])) return same[i];
    if (!strcmp(l, "fr")) return !strncmp(region, "CA", 2) ? "fr-CA" : "fr";
    if (!strcmp(l, "es")) return !*region || !strncmp(region, "ES", 2) ? "es" : "es-419";  // (Mexico, the Americas...)
    if (!strcmp(l, "zh"))  // (Taiwan, Hong Kong, Macau or the traditional script: traditional)
        return !strncmp(region, "TW", 2) || !strncmp(region, "HK", 2) || !strncmp(region, "MO", 2) ||
               !strncmp(region, "Hant", 4) ? "zh-TW" : "zh-CN";
    return "en-US";
}

// LANG_AUTO: the host's own language. Windows: the display language the player chose (GetUserDefaultUILanguage);
// Linux: LANG and the like (es_ES.UTF-8 -> es). macOS apps get no locale variables from the system: English there.
static const char *host_language(void) {
#if defined(_WIN32)
    wchar_t w[LOCALE_NAME_MAX_LENGTH];
    char e[LOCALE_NAME_MAX_LENGTH];
    if (!LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), w, LOCALE_NAME_MAX_LENGTH, 0) ||
        !WideCharToMultiByte(CP_UTF8, 0, w, -1, e, sizeof e, NULL, NULL))
        return "en-US";
    return language_of_locale(e);
#elif defined(__linux__)
    const char *e = getenv("LC_ALL");
    if (!e || !*e) e = getenv("LC_MESSAGES");
    if (!e || !*e) e = getenv("LANG");
    if (!e || !*e || !strcmp(e, "C") || !strcmp(e, "POSIX")) return "en-US";
    return language_of_locale(e);
#else
    return "en-US";
#endif
}

const char *settings_language(void) {
    int i = g_settings.language;
    return i > LANG_AUTO && i < N_LANGUAGES ? g_language_codes[i] : host_language();
}

const char *settings_language_name(void) {
    const char *c = settings_language();
    for (int i = 0; i < N_LANGUAGES; i++)
        if (!strcmp(c, g_language_codes[i])) return g_language_names[i];
    return "English";
}

void settings_load(void) {
    static bool loaded;
    if (loaded) return;
    loaded = true;
    FILE *f = fopen(SETTINGS_FILE, "r");
    if (!f) return;
    char line[256];
    bool tip_key = false, aspect_key = false;
    while (fgets(line, sizeof line, f)) {
        char key[64];
        char val[128];
        if (sscanf(line, " %63[^= ] = %127[^\n]", key, val) < 1) continue;
        if (!strcmp(key, "rando_seed")) {
            if (sscanf(line, " %63[^= ] = %127[^\n]", key, val) != 2) val[0] = 0;
            strlcpy(g_settings.rando_seed, val, sizeof g_settings.rando_seed);
            continue;
        }
        if (!strcmp(key, "aspect")) g_settings.aspect = !strcmp(val, "original") ? ASPECT_ORIGINAL : ASPECT_UNLOCKED;
        else if (!strcmp(key, "fullscreen")) g_settings.fullscreen = atoi(val) != 0;
        else if (!strcmp(key, "volume")) g_settings.volume = (float)atof(val);
        else if (!strcmp(key, "reverb")) g_settings.reverb = atoi(val) != 0;
        else if (!strcmp(key, "movie_audio")) g_settings.movie_audio = atoi(val) != 0;
        else if (!strcmp(key, "mute_in_background")) g_settings.mute_in_background = atoi(val) != 0;
        else if (!strcmp(key, "skip_intro")) g_settings.skip_intro = atoi(val) != 0;
        else if (!strcmp(key, "show_fps")) g_settings.show_fps = atoi(val) != 0;
        else if (!strcmp(key, "show_memory")) g_settings.show_memory = atoi(val) != 0;
        else if (!strcmp(key, "shader_prepare")) g_settings.shader_prepare = !strcmp(val, "while") ? SHADER_PREP_WHILE : SHADER_PREP_BEFORE;
        else if (!strcmp(key, "theme")) {  // (a name from g_theme_names; anything else: the default)
            g_settings.theme = THEME_DEFAULT;
            for (int i = 0; i < N_THEMES; i++)
                if (!strcmp(val, g_theme_names[i])) g_settings.theme = i;
        }
        else if (!strcmp(key, "resolution")) {
            int n = atoi(val);
            g_settings.res_mode = !strcmp(val, "dynamic") ? RES_DYNAMIC : (!strcmp(val, "75%") || !strcmp(val, "67%")) ? RES_Q75 :
                                  !strcmp(val, "50%") ? RES_Q50 : !strcmp(val, "25%") ? RES_Q25 :
                                  (n >= 1 && n <= 4) ? n : n > 4 ? 4 : RES_MATCH;  // (5x-8x were removed)
        }
        else if (!strcmp(key, "upscaler")) g_settings.upscaler = !strcmp(val, "bilinear") ? UPSCALE_BILINEAR : UPSCALE_SHARP;  // (metalfx / fsr1: this OS's)
        else if (!strcmp(key, "frame_gen"))
            g_settings.frame_gen = !strcmp(val, "120") ? FRAMEGEN_120 : !strcmp(val, "replay") ? FRAMEGEN_REPLAY : FRAMEGEN_OFF;
        else if (!strcmp(key, "frame_rate")) g_settings.frame_rate = !strcmp(val, "60");
        else if (!strcmp(key, "antialias")) g_settings.antialias = !strcmp(val, "off") ? AA_OFF : AA_SMAA;  // ("fxaa": SMAA now)
        else if (!strcmp(key, "inv_keys")) g_settings.inv_keys = atoi(val) != 0;
        else if (!strcmp(key, "dpad_move")) g_settings.dpad_move = atoi(val) != 0;
        else if (!strcmp(key, "menu_ab_swap")) g_settings.menu_ab_swap = atoi(val) != 0;
        else if (!strcmp(key, "pads_from_p2")) g_settings.pads_from_p2 = atoi(val) != 0;
        else if (!strcmp(key, "move_360")) g_settings.move_360 = atoi(val) != 0;
        else if (!strcmp(key, "blur_removal")) g_settings.blur_removal = atoi(val) != 0;
        else if (!strcmp(key, "hide_hero_icon")) g_settings.hide_hero_icon = atoi(val) != 0;
        else if (!strcmp(key, "mirror_mode")) g_settings.mirror_mode = atoi(val) != 0;
        else if (!strcmp(key, "prompts")) g_settings.prompts = !strcmp(val, "nintendo") ? PROMPTS_NINTENDO : !strcmp(val, "xbox") ?
                                                              PROMPTS_XBOX : !strcmp(val, "playstation") ? PROMPTS_PLAYSTATION :
                                                              !strcmp(val, "keyboard") ? PROMPTS_KEYBOARD : PROMPTS_AUTO;
        else if (!strcmp(key, "language")) {  // ("auto" or one of the game's codes; anything else: auto)
            g_settings.language = LANG_AUTO;
            for (int i = 1; i < N_LANGUAGES; i++)
                if (!strcmp(val, g_language_codes[i])) g_settings.language = i;
        }
        else if (!strcmp(key, "tracker")) g_settings.tracker = atoi(val) != 0;
        else if (!strcmp(key, "menu_tip_seen")) g_settings.menu_tip_seen = atoi(val) != 0, tip_key = true;
        else if (!strcmp(key, "aspect_asked")) g_settings.aspect_asked = atoi(val) != 0, aspect_key = true;
        else if (!strcmp(key, "chaos_letters"))
            g_settings.chaos_letters = !strcmp(val, "off") ? CHAOS_LETTERS_OFF : !strcmp(val, "explored") ? CHAOS_LETTERS_EXPLORED : CHAOS_LETTERS_MAP;
        else if (!strcmp(key, "cheat_hearts")) g_settings.cheat_hearts = atoi(val) != 0;
        else if (!strcmp(key, "cheat_ammo")) g_settings.cheat_ammo = atoi(val) != 0;
        else if (!strcmp(key, "cheat_rupees")) g_settings.cheat_rupees = atoi(val) != 0;
        else if (!strcmp(key, "cheat_hookshot")) g_settings.cheat_hookshot = atoi(val) != 0;
        else if (!strcmp(key, "no_buff_drops")) g_settings.no_buff_drops = atoi(val) != 0;
        else if (!strcmp(key, "diff_damage")) g_settings.diff_damage = (float)atof(val);
        else if (!strcmp(key, "diff_ohko")) g_settings.diff_ohko = atoi(val) != 0;
        else if (!strcmp(key, "diff_hero")) g_settings.diff_hero = atoi(val) != 0;
        else if (!strcmp(key, "tunic")) { for (int i = 0; i < N_TUNIC_COLOURS; i++) if (g_tunic_colours[i] && !strcmp(val, g_tunic_colours[i])) g_settings.tunic = i; }  // (a game may name fewer)
        else if (!strcmp(key, "hearts")) { for (int i = 0; i < N_HEART_COLOURS; i++) if (g_heart_colours[i] && !strcmp(val, g_heart_colours[i])) g_settings.hearts = i; }
        else if (!strcmp(key, "stick_deadzone_l")) {
            int n = atoi(val);
            g_settings.stick_deadzone_l = n < 0 ? 0 : n > 30 ? 30 : n;
        }
        else if (!strcmp(key, "stick_deadzone_r")) {
            int n = atoi(val);
            g_settings.stick_deadzone_r = n < 0 ? 0 : n > 30 ? 30 : n;
        }
        else bind_settings_load(key, val);  // bind_pad_* / bind_key_*: runtime/hle/bindings.c
    }
    fclose(f);
    if (!tip_key) g_settings.menu_tip_seen = true;  // (a settings file from before the note: not a first launch)
    if (!aspect_key) g_settings.aspect_asked = true;  // (likewise: the aspect ratio was chosen already)
    if (g_settings.volume < 0) g_settings.volume = 0;
    if (g_settings.volume > 2) g_settings.volume = 2;
    const char *si = getenv("RECOMP_SKIP_INTRO");
    if (si) g_settings.skip_intro = atoi(si) != 0;
    LOG("[settings] loaded %s\n", SETTINGS_FILE);
}

void settings_save(void) {
    FILE *f = fopen(SETTINGS_FILE, "w");
    if (!f) { LOG("[settings] cannot write %s\n", SETTINGS_FILE); return; }
    fprintf(f, "# " GAME_TITLE " settings (edited from the in-game menu: F1, Esc, or Minus+Plus on a controller)\n");
    fprintf(f, "aspect = %s\n", g_settings.aspect == ASPECT_ORIGINAL ? "original" : "unlocked");
    fprintf(f, "fullscreen = %d\n", g_settings.fullscreen);
    fprintf(f, "volume = %.2f\n", g_settings.volume);
    fprintf(f, "reverb = %d\n", g_settings.reverb);
    fprintf(f, "movie_audio = %d\n", g_settings.movie_audio);
    fprintf(f, "mute_in_background = %d\n", g_settings.mute_in_background);
    fprintf(f, "skip_intro = %d\n", g_settings.skip_intro);
    fprintf(f, "show_fps = %d\n", g_settings.show_fps);
    fprintf(f, "show_memory = %d\n", g_settings.show_memory);
    fprintf(f, "shader_prepare = %s\n", g_settings.shader_prepare == SHADER_PREP_WHILE ? "while" : "before");
    fprintf(f, "theme = %s\n", g_theme_names[g_settings.theme >= 0 && g_settings.theme < N_THEMES ? g_settings.theme : THEME_DEFAULT]);
    fprintf(f, "upscaler = %s\n", g_settings.upscaler == UPSCALE_METALFX ? "metalfx" : g_settings.upscaler == UPSCALE_FSR1 ? "fsr1" : "bilinear");
    fprintf(f, "frame_gen = %s\n", g_settings.frame_gen == FRAMEGEN_120 ? "120" : g_settings.frame_gen == FRAMEGEN_REPLAY ? "replay" : "off");
    fprintf(f, "frame_rate = %s\n", g_settings.frame_rate ? "60" : "game");
    fprintf(f, "antialias = %s\n", g_settings.antialias == AA_SMAA ? "smaa" : "off");
    if (g_settings.res_mode == RES_DYNAMIC) fprintf(f, "resolution = dynamic\n");
    else if (g_settings.res_mode == RES_Q75) fprintf(f, "resolution = 75%%\n");
    else if (g_settings.res_mode == RES_Q25) fprintf(f, "resolution = 25%%\n");
    else if (g_settings.res_mode == RES_Q50) fprintf(f, "resolution = 50%%\n");
    else if (g_settings.res_mode >= 1 && g_settings.res_mode <= 8) fprintf(f, "resolution = %dx\n", g_settings.res_mode);
    else fprintf(f, "resolution = match\n");
    fprintf(f, "inv_keys = %d\n", g_settings.inv_keys);
    fprintf(f, "dpad_move = %d\n", g_settings.dpad_move);
    fprintf(f, "menu_ab_swap = %d\n", g_settings.menu_ab_swap);
    fprintf(f, "pads_from_p2 = %d\n", g_settings.pads_from_p2);
    fprintf(f, "stick_deadzone_l = %d\n", g_settings.stick_deadzone_l);
    fprintf(f, "stick_deadzone_r = %d\n", g_settings.stick_deadzone_r);
    fprintf(f, "move_360 = %d\nblur_removal = %d\nhide_hero_icon = %d\n", g_settings.move_360, g_settings.blur_removal,
            g_settings.hide_hero_icon);
    static const char *const prompts[] = {"auto", "nintendo", "xbox", "playstation", "keyboard"};
    fprintf(f, "prompts = %s\n", prompts[g_settings.prompts >= 0 && g_settings.prompts <= PROMPTS_KEYBOARD ? g_settings.prompts : 0]);
    fprintf(f, "mirror_mode = %d\n", g_settings.mirror_mode);
    fprintf(f, "language = %s\n", g_language_codes[g_settings.language > LANG_AUTO && g_settings.language < N_LANGUAGES
                                                     ? g_settings.language : LANG_AUTO]);
    fprintf(f, "tracker = %d\n", g_settings.tracker);
    fprintf(f, "aspect_asked = %d\n", g_settings.aspect_asked);
    fprintf(f, "menu_tip_seen = %d\n", g_settings.menu_tip_seen);
    static const char *const letters[] = {"off", "explored", "map"};
    fprintf(f, "chaos_letters = %s\n", letters[g_settings.chaos_letters]);
    fprintf(f, "cheat_hearts = %d\ncheat_ammo = %d\ncheat_rupees = %d\n", g_settings.cheat_hearts, g_settings.cheat_ammo,
            g_settings.cheat_rupees);
    fprintf(f, "cheat_hookshot = %d\n", g_settings.cheat_hookshot);
    fprintf(f, "no_buff_drops = %d\n", g_settings.no_buff_drops);
    fprintf(f, "diff_damage = %.2f\ndiff_ohko = %d\ndiff_hero = %d\n", g_settings.diff_damage, g_settings.diff_ohko,
            g_settings.diff_hero);
    fprintf(f, "tunic = %s\nhearts = %s\n", g_tunic_colours[g_settings.tunic], g_heart_colours[g_settings.hearts]);
    bind_settings_save(f);
    fprintf(f, "rando_seed = %s\n", g_settings.rando_seed);
    fclose(f);
}

int g_frame_rate_boot = -1;
bool settings_shader_prepare_before(void) { return g_settings.shader_prepare == SHADER_PREP_BEFORE; }  // (nvn/vulkan/ahead.c)
