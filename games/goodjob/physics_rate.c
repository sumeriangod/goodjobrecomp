// Good Job! steps its physics a fixed 30 times a second (TimeManager's Fixed Timestep, 1/30, in Data/globalgamemanagers).
// At Video > Frame rate 60 a carried object, moved by the physics, then moved every other frame only: it lagged behind
// the player and left a trail. So the file's step reads 1/60 as the game loads it, at both Frame rate settings (at 30
// two steps fall in each frame, the picture as on the Switch): the step can't change once the game runs, the frame
// rate then can (nvn/objects.c display_pace), and the trail stays away at 60. The catch-up limit (Maximum Allowed
// Timestep) stays 1/15, which also caps a frame's Time.deltaTime. The game's slow motion (main+0x386e10) sets the step
// to its time scale times the step it read at start (main+0x386dd4), so it keeps the new one. The game's 86 readers of
// Time.fixedDeltaTime see the real step.
#include <stdint.h>
#include <string.h>

#include "rt.h"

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
        static const float step60 = 1 / 60.0f;
        memcpy(p, &step60, sizeof step60);
        LOG("[goodjob] physics: 60 steps a second\n");
        return;
    }
}
