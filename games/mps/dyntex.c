// Mario Party Superstars: nn::bezel::DynamicTexture, a texture the game fills on the CPU (Lock, write, Unlock) and the
// engine copies to the GPU at its next frame. Eatsa Pizza's (hsmg202) don't wait for that copy on Lock and are edited
// again at any time: its fragment check marks the pizza maps with zeros while it works, and copied mid-way they drew
// black squares where a player was eating. So the minigames' Unlock hands the renderer the data as it is then, and the
// copy takes that (runtime/nvn/objects.c nvn_snapshot_take). HLE_FUNC binds the NROs' import: main's own calls go
// straight to its Unlock.
#include <pthread.h>
#include <stdint.h>

#include "hle.h"

#define UNLOCK "_ZN2nn5bezel14DynamicTexture6UnlockEv"
#define LDR_IMPL 0xF9404000u  // Unlock+0: ldr x0, [x0, #0x80] (the implementation object)
#define LDR_SIZE 0xF9401002u  // Unlock+0x18: ldr x2, [x0, #0x20] (its buffer's size, flushed)
#define DATA 0x2a8            // Lock: str x0, [x19, #0x2a8] (the mapped buffer)

void nvn_snapshot_take(uint64_t addr, uint64_t size);

static uint64_t unlock;
static int known;

static void init(void) {
    unlock = guest_sym(UNLOCK);
    const uint32_t *w = (const uint32_t *)(uintptr_t)unlock;
    known = unlock && w[0] == LDR_IMPL && w[6] == LDR_SIZE;
    if (unlock && !known) LOG("[mps] dynamic textures: unknown DynamicTexture::Unlock code, copied as they are\n");
}

HLE_FUNC(UNLOCK, mps_dyntex_unlock) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, init);
    uint64_t lr = c->x[30], impl = known && c->x[0] ? *(uint64_t *)(uintptr_t)(c->x[0] + 0x80) : 0;
    uint64_t data = impl ? *(uint64_t *)(uintptr_t)(impl + DATA) : 0, size = impl ? *(uint64_t *)(uintptr_t)(impl + 0x20) : 0;
    if (data) nvn_snapshot_take(data, size);  // (before Unlock queues the copy)
    guest_call(c, unlock);
    c->x[30] = lr;
}
