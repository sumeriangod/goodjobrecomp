// Good Job! steps its physics a fixed 30 times a second (TimeManager's Fixed Timestep, 1/30, in Data/globalgamemanagers).
// At Video > Frame rate 60 a carried object, moved by the physics, then moved every other frame only: it lagged behind
// the player and left a trail. So with 60 the file's step reads 1/60 as the game loads it (and the catch-up limit
// 1/30 instead of 1/15). The game's slow motion (main+0x386e10) sets the step to its time scale times the step it read
// at start (main+0x386dd4), so it keeps the new one. The game's 86 readers of Time.fixedDeltaTime see the real step.
#include <stdint.h>
#include <string.h>

#include "rt.h"
#include "settings.h"

bool romfs_file_range(const char *suffix, uint64_t *off, uint64_t *size);  // (services/fs.c)

void game_romfs_read_patch(uint8_t *dst, uint64_t size, uint64_t off) {
    static uint64_t fo, fs;
    static int known = -1;
    if (known <= 0) known = romfs_file_range("/globalgamemanagers", &fo, &fs);  // (until the index is there)
    if (!known || off + size <= fo || off >= fo + fs) return;
    uint64_t a = off > fo ? off : fo, b = off + size < fo + fs ? off + size : fo + fs;
    // TimeManager: Fixed Timestep, Maximum Allowed Timestep, Time Scale, Maximum Particle Timestep (one in the file)
    static const float step30[4] = {1 / 30.0f, 1 / 15.0f, 1, 1};
    for (uint8_t *p = dst + (a - off), *end = dst + (b - off); p + sizeof step30 <= end; p++) {
        if (memcmp(p, step30, sizeof step30)) continue;
        g_frame_rate_boot = g_settings.frame_rate;
        if (g_frame_rate_boot) {
            static const float step60[2] = {1 / 60.0f, 1 / 30.0f};
            memcpy(p, step60, sizeof step60);
        }
        LOG("[goodjob] physics: %d steps a second (Frame rate %s)\n", g_frame_rate_boot ? 60 : 30,
            g_frame_rate_boot ? "60" : "30");
        return;
    }
}
