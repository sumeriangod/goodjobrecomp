// Good Job!'s button prompts in the Xbox / PlayStation / keyboard look (runtime/nvn/texpatch.h; the menu's "Button
// icons", Auto: the controller SDL reports), as in mpsrecomp's games/mps/texpatch.c. Textures of the textures/ui
// bundle, RGBA8, recognised by size and contents (FNV-1a of the rows as stored):
// - The prompts (prefabs/ui's InteractionPromptGUI) are a diamond of four dots, the right-hand one filled: always
//   the Switch's A. Its PromptPress (press) and PromptHoldBG (hold) are 34 x 34 white discs used only there; on
//   upload the name of the host button bound to A (bind_prompt_host: remaps follow) is cut out of the disc: B
//   (Xbox), a circle (PlayStation), the key ("K"; key_text). The other dots (PromptInActive) stay rings.
// - The menus' controlsButtons (54 x 54): the same diamond, top dot filled, turned on screen - 270 deg for A
//   (Confirm), 180 for B (Back), which prompt_bundles.c gives a copy of their own. The name of the button bound to A /
//   B is cut out of the filled dot, turned back so it reads upright on screen.
// - The shoulder prompt's PromptShoulderButtons (82 x 33): white keys with "L" and "R" cut out. Each letter is
//   filled in and the name bound to L / R cut out instead: LB / RB, L1 / R1, "Q" / "E".
// The Nintendo look changes nothing. shortcut: a host button without a name here (Back, Start) keeps the game's
// picture.
#include <SDL3/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "input_bind.h"
#include "nvn/texpatch.h"
#include "rt.h"
#include "settings.h"

int input_pad_family(void);  // (runtime/hle/input.c)
bool input_keyboard_prompts(void);

static const int bind_of[4] = {BIND_L, BIND_R, BIND_A, BIND_B};  // (the shoulder icon's keys, A and B's dots)

static int style(void) {  // 0 the game's own, 1 Xbox, 2 PlayStation, 3 keyboard
    switch (g_settings.prompts) {
    case PROMPTS_NINTENDO: return 0;
    case PROMPTS_XBOX: return 1;
    case PROMPTS_PLAYSTATION: return 2;
    case PROMPTS_KEYBOARD: return 3;
    default: return input_keyboard_prompts() ? 3 : input_pad_family();
    }
}

uint32_t texpatch_generation(void) {
    int st = style();
    uint32_t g = (uint32_t)st + 1;
    for (int s = 0; s < 4; s++) g = g * 31 + (uint32_t)((st == 3 ? g_bind_key[bind_of[s]] : bind_prompt_host(bind_of[s])) + 1);
    return g;
}

// ---- drawing: signed distances in pixels, upright (y down), the symbol cut out of the base shape
typedef struct { float x, y; } V;
static float len(float x, float y) { return sqrtf(x * x + y * y); }
static float sd_segment(V p, V a, V b, float r) {
    float bx = b.x - a.x, by = b.y - a.y, px = p.x - a.x, py = p.y - a.y;
    float h = (px * bx + py * by) / (bx * bx + by * by + 1e-9f);
    h = h < 0 ? 0 : h > 1 ? 1 : h;
    return len(px - bx * h, py - by * h) - r;
}

// The shoulder icons' and the keys' characters, as strokes in a 4 x 6 cell (y down); -1,-1 ends a stroke. \1 \2 \3 \4:
// arrows up, down, left, right.
#define RING 1.2f, 0, 2.8f, 0, 3.6f, .4f, 4, 1.2f, 4, 4.8f, 3.6f, 5.6f, 2.8f, 6, 1.2f, 6, .4f, 5.6f, 0, 4.8f, 0, 1.2f, \
             .4f, .4f, 1.2f, 0, -1, -1
static const float *glyph_strokes(char ch) {
    static const float L[] = {0, 0, 0, 6, 3.6f, 6, -1, -1, -9};
    static const float R[] = {0, 6, 0, 0, 2.5f, 0, 3.4f, .5f, 3.7f, 1.5f, 3.4f, 2.5f, 2.5f, 3, 0, 3, -1, -1,
                              2, 3, 3.8f, 6, -1, -1, -9};
    static const float B[] = {0, 0, 0, 6, 2.7f, 6, 3.6f, 5.4f, 3.8f, 4.5f, 3.5f, 3.6f, 2.6f, 3, 0, 3, -1, -1,
                              0, 0, 2.4f, 0, 3.3f, .45f, 3.5f, 1.4f, 3.2f, 2.5f, 2.6f, 3, -1, -1, -9};
    static const float T[] = {0, 0, 4, 0, -1, -1, 2, 0, 2, 6, -1, -1, -9};
    static const float ONE[] = {.9f, 1.3f, 2.2f, 0, 2.2f, 6, -1, -1, -9};
    static const float TWO[] = {.2f, 1.2f, .9f, .25f, 2, 0, 3, .25f, 3.7f, 1.1f, 3.6f, 2.2f, 0, 6, 3.9f, 6, -1, -1, -9};
    static const float A[] = {0, 6, 2, 0, 4, 6, -1, -1, .67f, 4, 3.33f, 4, -1, -1, -9};
    static const float C[] = {4, 1.2f, 3.6f, .4f, 2.8f, 0, 1.2f, 0, .4f, .4f, 0, 1.2f, 0, 4.8f, .4f, 5.6f, 1.2f, 6, 2.8f, 6,
                              3.6f, 5.6f, 4, 4.8f, -1, -1, -9};
    static const float D[] = {0, 0, 0, 6, 2.4f, 6, 3.4f, 5.6f, 4, 4.6f, 4, 1.4f, 3.4f, .4f, 2.4f, 0, 0, 0, -1, -1, -9};
    static const float E[] = {4, 0, 0, 0, 0, 6, 4, 6, -1, -1, 0, 3, 3, 3, -1, -1, -9};
    static const float F[] = {4, 0, 0, 0, 0, 6, -1, -1, 0, 3, 3, 3, -1, -1, -9};
    static const float G[] = {4, 1.2f, 3.6f, .4f, 2.8f, 0, 1.2f, 0, .4f, .4f, 0, 1.2f, 0, 4.8f, .4f, 5.6f, 1.2f, 6, 2.8f, 6,
                              3.6f, 5.6f, 4, 4.8f, 4, 3.2f, 2.2f, 3.2f, -1, -1, -9};
    static const float H[] = {0, 0, 0, 6, -1, -1, 4, 0, 4, 6, -1, -1, 0, 3, 4, 3, -1, -1, -9};
    static const float I[] = {2, 0, 2, 6, -1, -1, .8f, 0, 3.2f, 0, -1, -1, .8f, 6, 3.2f, 6, -1, -1, -9};
    static const float J[] = {4, 0, 4, 4.6f, 3.4f, 5.6f, 2.4f, 6, 1.6f, 6, .6f, 5.6f, 0, 4.6f, -1, -1, -9};
    static const float K[] = {0, 0, 0, 6, -1, -1, 4, 0, 0, 3.6f, -1, -1, 1.5f, 2.25f, 4, 6, -1, -1, -9};
    static const float M[] = {0, 6, 0, 0, 2, 3.6f, 4, 0, 4, 6, -1, -1, -9};
    static const float N[] = {0, 6, 0, 0, 4, 6, 4, 0, -1, -1, -9};
    static const float O[] = {RING, -9};
    static const float P[] = {0, 6, 0, 0, 2.6f, 0, 3.5f, .45f, 3.9f, 1.5f, 3.5f, 2.55f, 2.6f, 3, 0, 3, -1, -1, -9};
    static const float Q[] = {RING, 2.6f, 4.6f, 4, 6, -1, -1, -9};
    static const float S[] = {4, 1, 3.4f, .2f, 2.4f, 0, 1.6f, 0, .6f, .3f, 0, 1.2f, .3f, 2.3f, 1.4f, 2.8f, 2.6f, 3.2f, 3.7f, 3.7f,
                              4, 4.8f, 3.4f, 5.7f, 2.4f, 6, 1.6f, 6, .6f, 5.8f, 0, 5, -1, -1, -9};
    static const float U[] = {0, 0, 0, 4.6f, .6f, 5.6f, 1.6f, 6, 2.4f, 6, 3.4f, 5.6f, 4, 4.6f, 4, 0, -1, -1, -9};
    static const float V_[] = {0, 0, 2, 6, 4, 0, -1, -1, -9};
    static const float W[] = {0, 0, 1, 6, 2, 2.4f, 3, 6, 4, 0, -1, -1, -9};
    static const float X[] = {0, 0, 4, 6, -1, -1, 4, 0, 0, 6, -1, -1, -9};
    static const float Y[] = {0, 0, 2, 3, -1, -1, 4, 0, 2, 3, 2, 6, -1, -1, -9};
    static const float Z[] = {0, 0, 4, 0, 0, 6, 4, 6, -1, -1, -9};
    static const float ZERO[] = {RING, 3.2f, 1, .8f, 5, -1, -1, -9};
    static const float THREE[] = {.2f, .9f, 1, .15f, 2.6f, 0, 3.6f, .6f, 3.8f, 1.6f, 3.3f, 2.6f, 2.2f, 3, 1.2f, 3, -1, -1,
                                  2.2f, 3, 3.4f, 3.4f, 4, 4.4f, 3.7f, 5.5f, 2.7f, 6, 1.2f, 6, .2f, 5.2f, -1, -1, -9};
    static const float FOUR[] = {3, 6, 3, 0, 0, 4.2f, 4, 4.2f, -1, -1, -9};
    static const float FIVE[] = {3.8f, 0, .4f, 0, .2f, 2.8f, 1.4f, 2.4f, 2.6f, 2.4f, 3.6f, 2.9f, 4, 4, 3.7f, 5.3f, 2.7f, 6, 1.3f, 6,
                                 .2f, 5.3f, -1, -1, -9};
    static const float SIX[] = {3.6f, .5f, 2.7f, 0, 1.4f, 0, .5f, .6f, 0, 2, 0, 4.6f, .5f, 5.6f, 1.4f, 6, 2.6f, 6, 3.5f, 5.6f,
                                4, 4.6f, 4, 3.8f, 3.5f, 2.9f, 2.6f, 2.5f, 1.4f, 2.5f, .5f, 2.9f, 0, 3.8f, -1, -1, -9};
    static const float SEVEN[] = {0, 0, 4, 0, 1.4f, 6, -1, -1, -9};
    static const float EIGHT[] = {2, 2.8f, .8f, 2.4f, .3f, 1.4f, .8f, .3f, 2, 0, 3.2f, .3f, 3.7f, 1.4f, 3.2f, 2.4f, 2, 2.8f,
                                  .6f, 3.4f, 0, 4.5f, .6f, 5.6f, 2, 6, 3.4f, 5.6f, 4, 4.5f, 3.4f, 3.4f, 2, 2.8f, -1, -1, -9};
    static const float NINE[] = {.4f, 5.5f, 1.3f, 6, 2.6f, 6, 3.5f, 5.4f, 4, 4, 4, 1.4f, 3.5f, .4f, 2.6f, 0, 1.4f, 0, .5f, .4f,
                                 0, 1.4f, 0, 2.2f, .5f, 3.1f, 1.4f, 3.5f, 2.6f, 3.5f, 3.5f, 3.1f, 4, 2.2f, -1, -1, -9};
    static const float UP[] = {2, 6, 2, .4f, -1, -1, .4f, 2, 2, .2f, 3.6f, 2, -1, -1, -9};
    static const float DOWN[] = {2, 0, 2, 5.6f, -1, -1, .4f, 4, 2, 5.8f, 3.6f, 4, -1, -1, -9};
    static const float LEFT[] = {0, 3, 4, 3, -1, -1, 1.6f, 1.4f, 0, 3, 1.6f, 4.6f, -1, -1, -9};
    static const float RIGHT[] = {0, 3, 4, 3, -1, -1, 2.4f, 1.4f, 4, 3, 2.4f, 4.6f, -1, -1, -9};
    static const float MINUS[] = {.6f, 3, 3.4f, 3, -1, -1, -9};
    static const float PLUS[] = {2, 1.4f, 2, 4.6f, -1, -1, .4f, 3, 3.6f, 3, -1, -1, -9};
    static const float EQUALS[] = {.6f, 2.2f, 3.4f, 2.2f, -1, -1, .6f, 3.8f, 3.4f, 3.8f, -1, -1, -9};
    static const float COMMA[] = {2.2f, 5.2f, 1.6f, 6.6f, -1, -1, -9};
    static const float PERIOD[] = {1.8f, 5.6f, 2.2f, 5.6f, -1, -1, -9};
    static const float SEMI[] = {1.8f, 2.4f, 2.2f, 2.4f, -1, -1, 2.2f, 5.2f, 1.6f, 6.6f, -1, -1, -9};
    static const float SLASH[] = {3.6f, 0, .4f, 6, -1, -1, -9};
    static const float BACKSLASH[] = {.4f, 0, 3.6f, 6, -1, -1, -9};
    static const float QUOTE[] = {2, 0, 2, 1.8f, -1, -1, -9};
    static const float GRAVE[] = {1.4f, 0, 2.6f, 1.4f, -1, -1, -9};
    static const float LBRACKET[] = {2.8f, 0, 1.2f, 0, 1.2f, 6, 2.8f, 6, -1, -1, -9};
    static const float RBRACKET[] = {1.2f, 0, 2.8f, 0, 2.8f, 6, 1.2f, 6, -1, -1, -9};
    switch (ch) {
    case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D; case 'E': return E; case 'F': return F;
    case 'G': return G; case 'H': return H; case 'I': return I; case 'J': return J; case 'K': return K; case 'L': return L;
    case 'M': return M; case 'N': return N; case 'O': return O; case 'P': return P; case 'Q': return Q; case 'R': return R;
    case 'S': return S; case 'T': return T; case 'U': return U; case 'V': return V_; case 'W': return W; case 'X': return X;
    case 'Y': return Y; case 'Z': return Z;
    case '0': return ZERO; case '1': return ONE; case '2': return TWO; case '3': return THREE; case '4': return FOUR;
    case '5': return FIVE; case '6': return SIX; case '7': return SEVEN; case '8': return EIGHT; case '9': return NINE;
    case '\1': return UP; case '\2': return DOWN; case '\3': return LEFT; case '\4': return RIGHT;
    case '-': return MINUS; case '+': return PLUS; case '=': return EQUALS; case ',': return COMMA; case '.': return PERIOD;
    case ';': return SEMI; case '/': return SLASH; case '\\': return BACKSLASH; case '\'': return QUOTE; case '`': return GRAVE;
    case '[': return LBRACKET; case ']': return RBRACKET;
    }
    return NULL;
}
#undef RING

// The name a key gets on its icon, up to 3 characters glyph_strokes has; "" = unbound (the game's glyph stays)
static void key_text(int sc, char out[4]) {
    static const struct { int16_t sc; char s[4]; } named[] = {
        {SDL_SCANCODE_RETURN, "ENT"}, {SDL_SCANCODE_KP_ENTER, "ENT"}, {SDL_SCANCODE_ESCAPE, "ESC"},
        {SDL_SCANCODE_BACKSPACE, "BKS"}, {SDL_SCANCODE_TAB, "TAB"}, {SDL_SCANCODE_SPACE, "SPC"},
        {SDL_SCANCODE_CAPSLOCK, "CAP"}, {SDL_SCANCODE_LSHIFT, "SFT"}, {SDL_SCANCODE_RSHIFT, "SFT"},
        {SDL_SCANCODE_LCTRL, "CTL"}, {SDL_SCANCODE_RCTRL, "CTL"}, {SDL_SCANCODE_LALT, "ALT"}, {SDL_SCANCODE_RALT, "ALT"},
        {SDL_SCANCODE_INSERT, "INS"}, {SDL_SCANCODE_DELETE, "DEL"}, {SDL_SCANCODE_HOME, "HOM"}, {SDL_SCANCODE_END, "END"},
        {SDL_SCANCODE_PAGEUP, "PGU"}, {SDL_SCANCODE_PAGEDOWN, "PGD"}, {SDL_SCANCODE_UP, "\1"}, {SDL_SCANCODE_DOWN, "\2"},
        {SDL_SCANCODE_LEFT, "\3"}, {SDL_SCANCODE_RIGHT, "\4"}, {SDL_SCANCODE_KP_PLUS, "+"}, {SDL_SCANCODE_KP_MINUS, "-"},
    };
    out[0] = out[1] = 0;
    if (sc <= 0 || sc >= SDL_SCANCODE_COUNT) return;
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) { out[0] = (char)('A' + sc - SDL_SCANCODE_A); return; }
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_0) { out[0] = sc == SDL_SCANCODE_0 ? '0' : (char)('1' + sc - SDL_SCANCODE_1); return; }
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_0) {
        snprintf(out, 4, "N%c", sc == SDL_SCANCODE_KP_0 ? '0' : (char)('1' + sc - SDL_SCANCODE_KP_1));
        return;
    }
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) { snprintf(out, 4, "F%d", sc - SDL_SCANCODE_F1 + 1); return; }
    for (size_t i = 0; i < sizeof named / sizeof *named; i++)
        if (named[i].sc == sc) { memcpy(out, named[i].s, 4); return; }
    int k = 0;  // the rest: what SDL calls it, the characters there are glyphs for ("/", "Right GUI" -> "RIG")
    for (const char *n = SDL_GetScancodeName((SDL_Scancode)sc); n && *n && k < 3; n++) {
        char c = (char)toupper((unsigned char)*n);
        if (glyph_strokes(c)) out[k++] = c;
    }
    out[k] = 0;
}
static float sd_text(V p, const char *s, V c, float hgt, float weight) {  // (weight: the strokes' radius in cells)
    int n = (int)strlen(s);
    float k = hgt / 6, total = (n * 4 + (n - 1) * 1.6f) * k, d = 1e9f;
    for (int i = 0; i < n; i++) {
        const float *g = glyph_strokes(s[i]);
        float ox = c.x - total / 2 + i * 5.6f * k, oy = c.y - hgt / 2;
        for (int j = 0; g && g[j] != -9; j += 2) {
            if (g[j] < 0 || g[j + 2] < 0) continue;
            V a = {ox + g[j] * k, oy + g[j + 1] * k}, b = {ox + g[j + 2] * k, oy + g[j + 3] * k};
            d = fminf(d, sd_segment(p, a, b, weight * k));
        }
    }
    return d;
}


// ---- the icon: 82 x 33 RGBA8 (NVN RGBA8 or its sRGB twin), stored bottom row first as Unity keeps it
#define ICON_W 82
#define ICON_H 33
#define ICON_HASH 0xdd94c59e5a588094ull  // (FNV-1a 64 of its RGBA rows as stored)
// Each key's inside, all opaque in the game's icon around its letter, and the name's centre (upright, y down): the
// letter is filled in over that box, then the name cut out of it
static const struct { int x0, x1; float cx; } keys[2] = {{9, 37, 23.5f}, {47, 74, 61}};
enum { KEY_Y0 = 6, KEY_Y1 = 26 };  // (rows, the same counted either way: 33 - 1 - 26 = 6)
#define KEY_CY 16.0f

// ---- the filled dot (the Switch's A), 34 x 34: the white disc's radius round the middle, the name cut out of it
#define DOT 34
static const struct { uint64_t hash; float r; const char *what; } dots[2] = {
    {0x8d55f236edb82934ull, 16.5f, "press"},  // PromptPress: a white disc
    {0x2ebbbe1d1bc4478aull, 10, "hold"},      // PromptHoldBG: a white disc in a dark ring (the hold's fill goes round)
};
#define INACTIVE_HASH 0xde6778d1f174c6dbull  // PromptInActive: the other dots' ring, left as it is

// The name of what the Switch's `slot` is on now, in look st: text, or (PlayStation's face buttons) *shape 1-4 =
// cross, circle, square, triangle. false: none here (the game's picture stays)
static bool slot_name(int st, int slot, char text[4], int *shape) {
    text[0] = 0, *shape = 0;
    if (st == 3) return key_text(g_bind_key[slot], text), text[0] != 0;
    static const char *const xb[PADB_HOST_COUNT] = {
        [SDL_GAMEPAD_BUTTON_SOUTH] = "A", [SDL_GAMEPAD_BUTTON_EAST] = "B", [SDL_GAMEPAD_BUTTON_WEST] = "X",
        [SDL_GAMEPAD_BUTTON_NORTH] = "Y", [SDL_GAMEPAD_BUTTON_LEFT_STICK] = "LS", [SDL_GAMEPAD_BUTTON_RIGHT_STICK] = "RS",
        [SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = "LB", [SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = "RB",
        [SDL_GAMEPAD_BUTTON_DPAD_UP] = "\1", [SDL_GAMEPAD_BUTTON_DPAD_DOWN] = "\2", [SDL_GAMEPAD_BUTTON_DPAD_LEFT] = "\3",
        [SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = "\4", [PADB_LTRIGGER] = "LT", [PADB_RTRIGGER] = "RT"};
    static const char *const ps[PADB_HOST_COUNT] = {
        [SDL_GAMEPAD_BUTTON_LEFT_STICK] = "L3", [SDL_GAMEPAD_BUTTON_RIGHT_STICK] = "R3",
        [SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = "L1", [SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = "R1",
        [SDL_GAMEPAD_BUTTON_DPAD_UP] = "\1", [SDL_GAMEPAD_BUTTON_DPAD_DOWN] = "\2", [SDL_GAMEPAD_BUTTON_DPAD_LEFT] = "\3",
        [SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = "\4", [PADB_LTRIGGER] = "L2", [PADB_RTRIGGER] = "R2"};
    int h = bind_prompt_host(slot);
    if (h < 0 || h >= PADB_HOST_COUNT) return false;
    if (st == 2 && h <= SDL_GAMEPAD_BUTTON_NORTH) {
        static const int shp[4] = {[SDL_GAMEPAD_BUTTON_SOUTH] = 1, [SDL_GAMEPAD_BUTTON_EAST] = 2,
                                   [SDL_GAMEPAD_BUTTON_WEST] = 3, [SDL_GAMEPAD_BUTTON_NORTH] = 4};
        return *shape = shp[h], true;
    }
    const char *n = (st == 1 ? xb : ps)[h];
    if (!n) return false;
    snprintf(text, 4, "%s", n);
    return true;
}

// The name in a disc of radius r round c (upright): text as tall as fits, or PlayStation's shapes as mpsrecomp draws
// them (m: the button's size)
static float sd_name(V p, V c, float r, const char *text, int shape) {
    float m = 2.08f * r, t = .055f * m;
    switch (shape) {
    case 1: {
        float q = .2f * m;
        return fminf(sd_segment(p, (V){c.x - q, c.y - q}, (V){c.x + q, c.y + q}, t),
                     sd_segment(p, (V){c.x - q, c.y + q}, (V){c.x + q, c.y - q}, t));
    }
    case 2: return fabsf(len(p.x - c.x, p.y - c.y) - .22f * m) - t;
    case 3: {  // (a square's outline)
        float q = .19f * m, dx = fabsf(p.x - c.x) - q, dy = fabsf(p.y - c.y) - q;
        return fabsf(len(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0)) - t;
    }
    case 4: {
        float q = .25f * m, cy = c.y + .04f * m;
        V a = {c.x, cy - q}, b = {c.x + q * .866f, cy + q * .5f}, d = {c.x - q * .866f, cy + q * .5f};
        return fminf(sd_segment(p, a, b, t), fminf(sd_segment(p, b, d, t), sd_segment(p, d, a, t)));
    }
    }
    int n = (int)strlen(text);
    return sd_text(p, text, c, fminf(.9f * r, 1.25f * r * 6 / (n * 4 + (n - 1) * 1.6f)), .75f);
}

static void apply_dot(int st, uint8_t *px, uint32_t row, uint64_t hs) {
    int d = hs == dots[0].hash ? 0 : hs == dots[1].hash ? 1 : -1;
    if (d < 0) {
        static bool said;
        if (hs != INACTIVE_HASH && !said)
            said = true, LOG("[texpatch] a 34x34 texture that isn't a prompt dot (%016llx)\n", (unsigned long long)hs);
        return;
    }
    char text[4];
    int shape;
    if (!slot_name(st, BIND_A, text, &shape)) return;
    V c = {DOT / 2.0f, DOT / 2.0f};
    for (int y = 0; y < DOT; y++)
        for (int x = 0; x < DOT; x++) {
            float a = .5f + sd_name((V){x + .5f, DOT - y - .5f}, c, dots[d].r, text, shape);  // (stored bottom row first)
            uint8_t *o = px + (size_t)y * row + (size_t)x * 4;
            if (a < 1) o[3] = (uint8_t)(o[3] * (a < 0 ? 0 : a) + .5f);
        }
    LOG("[texpatch] A dot (%s): \"%s\"%s\n", dots[d].what, text, shape ? " (a PlayStation shape)" : "");
}

// ---- the menus' prompt, 54 x 54: the filled (top) dot's middle and radius as stored upright, the name turned the
// way the picture is on screen (quarter turns clockwise)
#define MENU 54
extern bool g_prompt_bundles;  // (prompt_bundles.c: the B prompts have their copy)
static const struct { uint64_t hash; int slot, turn; const char *what; } menus[2] = {
    {0x6a5435e8d9554646ull, BIND_A, 1, "A"},  // controlsButtons (270 deg)
    {0x3e6481973a69a66bull, BIND_B, 2, "B"},  // its copy, prompt_bundles.c's circle_small (180 deg)
};
#define MENU_DOT_X 27.2f
#define MENU_DOT_Y 12.05f
#define MENU_R 9.0f

static V turned(V p, int q) {  // p turned q quarter turns clockwise round the picture's middle (y down)
    V d = {p.x - MENU / 2.0f, p.y - MENU / 2.0f};
    for (; q; q--) d = (V){-d.y, d.x};
    return (V){MENU / 2.0f + d.x, MENU / 2.0f + d.y};
}

static void apply_menu(int st, uint8_t *px, uint32_t row, uint64_t hs) {
    int m = hs == menus[0].hash ? 0 : hs == menus[1].hash ? 1 : -1;
    if (m < 0) {
        static bool said;
        if (!said) said = true, LOG("[texpatch] a 54x54 texture that isn't a menu prompt (%016llx)\n", (unsigned long long)hs);
        return;
    }
    char text[4];
    int shape;
    if (!g_prompt_bundles || !slot_name(st, menus[m].slot, text, &shape)) return;  // (no copies: A's is B's too)
    V c = turned((V){MENU_DOT_X, MENU_DOT_Y}, menus[m].turn);
    for (int y = 0; y < MENU; y++)
        for (int x = 0; x < MENU; x++) {
            V p = turned((V){x + .5f, MENU - y - .5f}, menus[m].turn);  // (stored bottom row first)
            float a = .5f + sd_name(p, c, MENU_R, text, shape);
            uint8_t *o = px + (size_t)y * row + (size_t)x * 4;
            if (a < 1) o[3] = (uint8_t)(o[3] * (a < 0 ? 0 : a) + .5f);
        }
    LOG("[texpatch] menu prompt %s: \"%s\"%s\n", menus[m].what, text, shape ? " (a PlayStation shape)" : "");
}

static const int sizes[3][2] = {{ICON_W, ICON_H}, {DOT, DOT}, {MENU, MENU}};  // (by id)

int texpatch_identify(const NvnTexture *t) {
    if (t->levels != 1 || (t->format != 0x25 && t->format != 0x38)) return -1;
    // (by size here; the contents are checked as they are uploaded, texpatch_apply)
    for (int i = 0; i < 3; i++)
        if (t->width == (uint32_t)sizes[i][0] && t->height == (uint32_t)sizes[i][1]) return i;
    return -1;
}

void texpatch_apply(int id, uint32_t lv, uint8_t *px, uint32_t w, uint32_t h, uint32_t row) {
    int st = style();
    if (lv || !st || id < 0 || id > 2 || w != (uint32_t)sizes[id][0] || h != (uint32_t)sizes[id][1]) return;
    uint64_t hs = 0xcbf29ce484222325ull;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t i = 0; i < w * 4; i++) hs = (hs ^ px[(size_t)y * row + i]) * 0x100000001b3ull;
    if (id) { (id == 1 ? apply_dot : apply_menu)(st, px, row, hs); return; }
    if (hs != ICON_HASH) {
        static bool said;
        if (!said) said = true, LOG("[texpatch] an 82x33 texture that isn't the shoulder icon (%016llx)\n", (unsigned long long)hs);
        return;
    }
    static const char *const xb[] = {"LB", "RB", "LT", "RT"}, *const ps[] = {"L1", "R1", "L2", "R2"};
    char text[2][4] = {"", ""};
    for (int s = 0; s < 2; s++) {
        if (st == 3) {
            key_text(g_bind_key[bind_of[s]], text[s]);
        } else {
            int host = bind_prompt_host(bind_of[s]);
            int i = host == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER ? 0 : host == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER ? 1
                  : host == PADB_LTRIGGER ? 2 : host == PADB_RTRIGGER ? 3 : -1;
            if (i >= 0) snprintf(text[s], sizeof text[s], "%s", st == 1 ? xb[i] : ps[i]);
        }
        if (!text[s][0]) continue;
        int n = (int)strlen(text[s]);
        float hgt = fminf(n == 1 ? 16 : 13, 22 * 6 / (n * 4 + (n - 1) * 1.6f));  // (the game's letter: 16 px)
        V c = {keys[s].cx, KEY_CY};
        for (int y = KEY_Y0; y <= KEY_Y1; y++)
            for (int x = keys[s].x0; x <= keys[s].x1; x++) {
                V p = {x + .5f, (float)h - y - .5f};  // (stored bottom row first)
                float a = .5f + sd_text(p, text[s], c, hgt, .75f);
                uint8_t *o = px + (size_t)y * row + (size_t)x * 4;
                o[0] = o[1] = o[2] = 255;
                o[3] = (uint8_t)(255 * (a < 0 ? 0 : a > 1 ? 1 : a) + .5f);
            }
    }
    LOG("[texpatch] shoulder icon: \"%s\" / \"%s\"\n", text[0], text[1]);
}
