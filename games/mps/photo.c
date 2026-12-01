// Mario Party Superstars: the photo a finished board saves. The game JPEG-encodes it (1920x1080, quality 90, into a
// 512 KB buffer; 1.1.0 main+0x436d18) and, when it doesn't fit, tries again at quality 80, 70 ... 10. libjpeg reports
// the overflow by longjmp back to the setjmp in the SDK's Encode, mid-function, where recompiled code can't resume (no
// guest setjmp/longjmp): two players' games stopped there ("no function at <Encode+0x23c>"). Ours overflows more often
// than the console's: the game reads the photo from the texture's own memory, which the renderer doesn't write back
// (stale bytes compress worse). main's calls to Encode come here instead: the SDK's Encode runs under a host setjmp,
// and a longjmp landing on its setjmp return point ends it with the status libjpeg's error handler stored, as on the
// console, so the game's own retry goes on.
#include <pthread.h>
#include <setjmp.h>
#include <stdint.h>

#include "hle.h"

#define ENCODE "_ZN2nn5image11JpegEncoder6EncodeEPmPvmS3_mPNS0_11ExifBuilderE"
#define LANDING 0x23c        // Encode+0x238 bl setjmp, +0x23c cbz w0: where a longjmp lands (w0 = 1)
#define LDR_STATUS 0xB941F3F4u  // +0x240 ldr w20, [sp, #0x1f0]: the status the error handler stored = Encode's result
#define STATUS 0x1f0
#define MSG_CODE (0x10 + 0x28)  // Encode's jpeg_error_mgr (sp+0x10, jpeg_std_error), its msg_code

static __thread struct { jmp_buf jb; Cpu saved; int active; uint32_t status; } g;
static uint64_t encode;  // the SDK's Encode (0: not the code known here, called unguarded)

static void landed(Cpu *c) {
    if (!g.active) FATAL("photo: libjpeg error outside a guarded Encode\n");
    g.status = *(uint32_t *)(uintptr_t)(c->sp + STATUS);
    LOG("[mps] photo: JPEG encoding failed (libjpeg message %d, status %#x)\n",
        *(int *)(uintptr_t)(c->sp + MSG_CODE), g.status);
    longjmp(g.jb, 1);  // (as runtime/kernel.c ends a guest thread from inside its code)
}

static void init(void) {
    uint64_t a = guest_sym(ENCODE);
    const uint32_t *w = (const uint32_t *)(uintptr_t)(a + LANDING - 4);
    if ((w[0] & 0xFC000000u) != 0x94000000u || (w[1] & 0xFF00001Fu) != 0x34000000u || w[2] != LDR_STATUS) {
        LOG("[mps] photo: unknown JpegEncoder::Encode code, its errors stay unhandled\n");
        return;
    }
    encode = a;
    hle_override(a + LANDING, landed, "JpegEncoder::Encode error return");
}

HLE_FUNC(ENCODE, mps_jpeg_encode) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, init);
    uint64_t lr = c->x[30];
    if (!encode) {
        guest_call(c, guest_sym(ENCODE));
        c->x[30] = lr;
        return;
    }
    g.saved = *c;
    if (setjmp(g.jb)) {  // landed(): the guest frames in between are dropped, its registers as at entry
        g.active = 0;
        *c = g.saved;
        c->x[0] = g.status;
        return;
    }
    g.active = 1;
    guest_call(c, encode);
    g.active = 0;
    c->x[30] = lr;
}
