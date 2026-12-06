// Good Job!'s menus draw their button prompts with one picture, textures/ui's controlsButtons (a diamond of four dots,
// the top one filled), turned: 270 deg - the right-hand dot, the Switch's A (Confirm, Press to start) - or 180 - the
// bottom one, B (Back). One texture can't carry two button names (texpatch.c), so before the game starts the B ones
// get a picture of their own: in copies of three of the game's asset bundles, laid over the RomFS
// (game_romfs_overlay), the B prompts' sprite is textures/ui's circle_small - a sprite no scene or prefab uses - and
// circle_small's pixels are controlsButtons' (one invisible pixel apart, so texpatch.c tells them apart; the database
// bundle's own circle_small, the same pixels, stays). The copies are stored uncompressed (the game's are LZMA) in
// <data>/generated/prompt_bundles, made once (stamp.txt: the game's sizes). Every change is checked against the bytes
// it replaces; a game whose files differ gets no copies, and the prompts stay as the game draws them.
// Offsets and hashes: private/scripts/prompt_patches.py.
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "paths.h"
#include "platform.h"
#include "rt.h"

extern const char *g_romfs_dir;                                                     // (runtime/main.c)
bool romfs_file_range(const char *suffix, uint64_t *off, uint64_t *size);           // (services/fs.c)
size_t lz4_decompress(const uint8_t *src, size_t srclen, uint8_t *dst, size_t dstlen);  // (runtime/loader.c)

bool g_prompt_bundles;  // the copies are served (texpatch.c names the menus' prompts only then)

#define AB "Data/StreamingAssets/AssetBundles/"
enum { PREFABS, SCENES, TEXTURES, NBUNDLES };
static const struct { const char *rel; uint32_t size; } bundles[NBUNDLES] = {  // (size: uncompressed)
    {AB "prefabs/ui", 1491400}, {AB "core/mainscenes", 1513762}, {AB "textures/ui", 15195532}};
// The B prompts' Image m_Sprite (prefabs/ui's prefabs, core/mainscenes' BuildPlayer-GUI scene): its PathID's offset
// and the FileID before it (textures/ui in that file's externals)
static const struct { uint8_t b; uint32_t off; int32_t file; } b_sprites[] = {
    {PREFABS, 0x8a550, 3},  {PREFABS, 0x8bac8, 3},  {PREFABS, 0x127548, 3}, {PREFABS, 0x12a018, 3},
    {PREFABS, 0x140c68, 3}, {SCENES, 0xfb750, 9},   {SCENES, 0x107138, 9},  {SCENES, 0x118270, 9},
    {SCENES, 0x1192d0, 9},  {SCENES, 0x129ea8, 9},
};
#define CB_SPRITE 7537265246656420522LL  // controlsButtons' sprite (textures/ui)
#define CS_SPRITE 3303570171442541629LL  // circle_small's
#define CB_PIXELS 0xa17568u              // their 54 x 54 RGBA8 pixels in textures/ui (its .resS)
#define CS_PIXELS 0xc7b1ecu
#define PIXELS_SIZE (54 * 54 * 4)
#define CB_HASH 0x6a5435e8d9554646ull
#define CS_HASH 0x07dcc522e4f1bc35ull

static uint64_t fnv(const uint8_t *p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    while (n--) h = (h ^ *p++) * 0x100000001b3ull;
    return h;
}

// ---- LZMA (7-Zip's, as LZMA SDK's LzmaSpec.cpp decodes it): 5 property bytes, then the range-coded stream
typedef struct { const uint8_t *p, *end; uint32_t range, code; } Rc;
static uint32_t rc_in(Rc *r) { return r->p < r->end ? *r->p++ : 0; }
static unsigned rc_bit(Rc *r, uint16_t *pr) {
    uint32_t bound = (r->range >> 11) * *pr;
    unsigned b;
    if (r->code < bound) *pr += (2048 - *pr) >> 5, r->range = bound, b = 0;
    else *pr -= *pr >> 5, r->code -= bound, r->range -= bound, b = 1;
    if (r->range < (1u << 24)) r->range <<= 8, r->code = r->code << 8 | rc_in(r);
    return b;
}
static unsigned rc_tree(Rc *r, uint16_t *pr, int bits) {
    unsigned m = 1;
    for (int i = 0; i < bits; i++) m = m << 1 | rc_bit(r, pr + m);
    return m - (1u << bits);
}
static unsigned rc_rtree(Rc *r, uint16_t *pr, int bits) {
    unsigned m = 1, s = 0;
    for (int i = 0; i < bits; i++) {
        unsigned b = rc_bit(r, pr + m);
        m = m << 1 | b, s |= b << i;
    }
    return s;
}
static uint32_t rc_direct(Rc *r, int bits) {
    uint32_t v = 0;
    while (bits--) {
        r->range >>= 1, r->code -= r->range;
        uint32_t t = 0 - (r->code >> 31);
        r->code += r->range & t;
        if (r->range < (1u << 24)) r->range <<= 8, r->code = r->code << 8 | rc_in(r);
        v = (v << 1) + t + 1;
    }
    return v;
}
typedef struct { uint16_t choice, choice2, low[16][8], mid[16][8], high[256]; } LenProbs;
static unsigned rc_len(Rc *r, LenProbs *l, unsigned ps) {
    if (!rc_bit(r, &l->choice)) return rc_tree(r, l->low[ps], 3);
    if (!rc_bit(r, &l->choice2)) return 8 + rc_tree(r, l->mid[ps], 3);
    return 16 + rc_tree(r, l->high, 8);
}
typedef struct {
    uint16_t is_match[12 << 4], is_rep[12], rep_g0[12], rep_g1[12], rep_g2[12], rep0_long[12 << 4];
    uint16_t slot[4][64], pos[115], align[16];
    LenProbs len, rep_len;
    uint16_t lit[];  // (0x300 << (lc + lp))
} LzmaProbs;

static bool lzma_decode(const uint8_t *src, size_t n, uint8_t *out, size_t want) {
    if (n < 10 || src[0] >= 9 * 5 * 5) return false;
    unsigned lc = src[0] % 9, lp = src[0] / 9 % 5, pb = src[0] / 45;  // (the dictionary size: every match is in out)
    Rc r = {src + 5, src + n, 0xFFFFFFFFu, 0};
    if (rc_in(&r)) return false;
    for (int i = 0; i < 4; i++) r.code = r.code << 8 | rc_in(&r);
    size_t nprobs = sizeof(LzmaProbs) / 2 + ((size_t)0x300 << (lc + lp));
    LzmaProbs *s = malloc(nprobs * 2);
    if (!s) return false;
    for (size_t i = 0; i < nprobs; i++) ((uint16_t *)s)[i] = 1024;
    uint32_t rep0 = 0, rep1 = 0, rep2 = 0, rep3 = 0;
    unsigned state = 0;
    size_t pos = 0;
    bool ok = true;
    while (pos < want) {
        unsigned ps = (unsigned)pos & ((1u << pb) - 1);
        if (!rc_bit(&r, &s->is_match[state << 4 | ps])) {  // a literal
            unsigned prev = pos ? out[pos - 1] : 0, sym = 1;
            uint16_t *pr = s->lit + 0x300 * ((((unsigned)pos & ((1u << lp) - 1)) << lc) + (prev >> (8 - lc)));
            if (state >= 7) {  // (after a match: guided by the byte the last distance points at)
                unsigned mb = out[pos - rep0 - 1];
                do {
                    unsigned m = mb >> 7 & 1, b;
                    mb <<= 1;
                    b = rc_bit(&r, pr + ((1 + m) << 8) + sym);
                    sym = sym << 1 | b;
                    if (m != b) break;
                } while (sym < 0x100);
            }
            while (sym < 0x100) sym = sym << 1 | rc_bit(&r, pr + sym);
            out[pos++] = (uint8_t)sym;
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        unsigned len;
        if (rc_bit(&r, &s->is_rep[state])) {  // a repeated distance
            if (!pos) { ok = false; break; }
            if (!rc_bit(&r, &s->rep_g0[state])) {
                if (!rc_bit(&r, &s->rep0_long[state << 4 | ps])) {  // one byte
                    state = state < 7 ? 9 : 11;
                    out[pos] = out[pos - rep0 - 1], pos++;
                    continue;
                }
            } else {
                uint32_t d;
                if (!rc_bit(&r, &s->rep_g1[state])) {
                    d = rep1;
                } else {
                    if (!rc_bit(&r, &s->rep_g2[state])) d = rep2;
                    else d = rep3, rep3 = rep2;
                    rep2 = rep1;
                }
                rep1 = rep0, rep0 = d;
            }
            len = rc_len(&r, &s->rep_len, ps);
            state = state < 7 ? 8 : 11;
        } else {  // a match: length, then distance
            rep3 = rep2, rep2 = rep1, rep1 = rep0;
            len = rc_len(&r, &s->len, ps);
            state = state < 7 ? 7 : 10;
            unsigned slot = rc_tree(&r, s->slot[len < 3 ? len : 3], 6);
            if (slot < 4) {
                rep0 = slot;
            } else {
                int nd = (int)(slot >> 1) - 1;
                rep0 = (2 | (slot & 1)) << nd;
                if (slot < 14) rep0 += rc_rtree(&r, s->pos + rep0 - slot, nd);
                else rep0 += rc_direct(&r, nd - 4) << 4, rep0 += rc_rtree(&r, s->align, 4);
                if (rep0 == 0xFFFFFFFFu) break;  // (the end marker)
            }
        }
        len += 2;
        if (rep0 >= pos || len > want - pos) { ok = false; break; }
        for (; len; len--, pos++) out[pos] = out[pos - rep0 - 1];
    }
    free(s);
    return ok && pos == want && r.p <= r.end;
}

// ---- UnityFS bundles (format 6, Unity 2018.4's): unpacked, then written back with every block stored as it is
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put_be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }

static bool unpack_block(const uint8_t *src, size_t n, uint8_t *dst, size_t want, unsigned kind) {
    switch (kind) {
    case 0: return n == want && (memcpy(dst, src, n), true);
    case 1: return lzma_decode(src, n, dst, want);
    case 2: case 3: return lz4_decompress(src, n, dst, want) == want;  // (LZ4, LZ4HC)
    }
    return false;
}

typedef struct {
    size_t head;            // the header up to the sizes (signature, format, versions)
    uint32_t flags;
    uint8_t *info;          // the block and file list, its blocks marked stored
    uint32_t info_size;
    uint8_t *data;          // the blocks' bytes
    size_t size;
} Bundle;

static bool unpack(const uint8_t *b, size_t len, Bundle *u) {
    memset(u, 0, sizeof *u);
    if (len < 64 || memcmp(b, "UnityFS", 8) || be32(b + 8) != 6) return false;
    size_t o = 12;
    for (int s = 0; s < 2; s++) {
        while (o < len && b[o]) o++;
        o++;
    }
    if (o + 20 > len) return false;
    u->head = o;
    uint32_t csz = be32(b + o + 8), usz = be32(b + o + 12);
    u->flags = be32(b + o + 16);
    o += 20;
    if (u->flags & 0x80 || csz > len - o || usz < 24) return false;  // (a list at the end: not in this game)
    u->info = malloc(usz), u->info_size = usz;
    if (!u->info || !unpack_block(b + o, csz, u->info, usz, u->flags & 0x3F)) return false;
    o += csz;
    uint32_t nb = be32(u->info + 16);
    if (nb > (usz - 24) / 10) return false;
    for (uint32_t i = 0; i < nb; i++) u->size += be32(u->info + 20 + i * 10);
    if (!(u->data = malloc(u->size ? u->size : 1))) return false;
    size_t d = 0;
    for (uint32_t i = 0; i < nb; i++) {
        uint8_t *e = u->info + 20 + i * 10;
        uint32_t us = be32(e), cs = be32(e + 4);
        if (cs > len - o || !unpack_block(b + o, cs, u->data + d, us, e[9] & 0x3F)) return false;
        o += cs, d += us;
        put_be32(e + 4, us), e[9] &= ~0x3F;  // (stored)
    }
    return true;
}

static bool write_bundle(const char *path, const uint8_t *orig, const Bundle *u) {
    uint8_t h[20];
    uint64_t total = u->head + sizeof h + u->info_size + u->size;
    put_be32(h, (uint32_t)(total >> 32)), put_be32(h + 4, (uint32_t)total);
    put_be32(h + 8, u->info_size), put_be32(h + 12, u->info_size), put_be32(h + 16, u->flags & ~0xBFu);  // (stored)
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(orig, 1, u->head, f) == u->head && fwrite(h, 1, sizeof h, f) == sizeof h &&
              fwrite(u->info, 1, u->info_size, f) == u->info_size && fwrite(u->data, 1, u->size, f) == u->size;
    return fclose(f) == 0 && ok;
}

// ---- the game's files (the RomFS folder, or romfs.bin: its index is built before the overlay is asked for)
static uint8_t *read_game_file(const char *rel, size_t *len) {
    char p[1300];
    snprintf(p, sizeof p, "%s/%s", g_romfs_dir, rel);
    FILE *f = fopen(p, "rb");
    if (f) {
        struct stat st;
        uint8_t *b = !fstat(fileno(f), &st) && st.st_size > 0 ? malloc((size_t)st.st_size) : NULL;
        *len = b && fread(b, 1, (size_t)st.st_size, f) == (size_t)st.st_size ? (size_t)st.st_size : 0;
        fclose(f);
        if (!*len) free(b), b = NULL;
        return b;
    }
    uint64_t off, size;
    snprintf(p, sizeof p, "/%s", rel);
    if (!romfs_file_range(p, &off, &size)) return NULL;
    snprintf(p, sizeof p, "%s.bin", g_romfs_dir);
    int fd = open(p, O_RDONLY);
    uint8_t *b = fd >= 0 ? malloc((size_t)size) : NULL;
    *len = b && pread(fd, b, (size_t)size, (off_t)off) == (ssize_t)size ? (size_t)size : 0;
    if (fd >= 0) close(fd);
    if (!*len) free(b), b = NULL;
    return b;
}

static void mkdirs_for(char *path) {  // (the folders up to the file's)
    for (char *p = path + 1; *p; p++)
        if (*p == '/') *p = 0, mkdir(path, 0755), *p = '/';
}

// The copies, changed (false + why: none made)
static bool make_copies(const char *dir, char *why, size_t cap) {
    uint8_t *src[NBUNDLES] = {0};
    size_t len[NBUNDLES];
    Bundle u[NBUNDLES];
    memset(u, 0, sizeof u);
    bool ok = false;
    int b = 0;
    for (; b < NBUNDLES; b++) {
        if (!(src[b] = read_game_file(bundles[b].rel, &len[b]))) { snprintf(why, cap, "can't read %s", bundles[b].rel); goto out; }
        if (!unpack(src[b], len[b], &u[b]) || u[b].size != bundles[b].size) {
            snprintf(why, cap, "%s isn't the one known", bundles[b].rel);
            goto out;
        }
    }
    for (size_t i = 0; i < sizeof b_sprites / sizeof *b_sprites; i++) {  // the B prompts' sprite: circle_small's
        uint8_t *p = u[b_sprites[i].b].data + b_sprites[i].off;
        int32_t file;
        int64_t sprite;
        memcpy(&file, p - 4, 4), memcpy(&sprite, p, 8);
        if (file != b_sprites[i].file || sprite != CB_SPRITE) { snprintf(why, cap, "a menu prompt isn't where it was"); goto out; }
        sprite = CS_SPRITE;
        memcpy(p, &sprite, 8);
    }
    uint8_t *tex = u[TEXTURES].data;  // circle_small's pixels: controlsButtons', the first (transparent) one's red 254
    if (fnv(tex + CB_PIXELS, PIXELS_SIZE) != CB_HASH || fnv(tex + CS_PIXELS, PIXELS_SIZE) != CS_HASH ||
        memcmp(tex + CB_PIXELS, "\xff\xff\xff\x00", 4)) {
        snprintf(why, cap, "the prompt pictures aren't the ones known");
        goto out;
    }
    memcpy(tex + CS_PIXELS, tex + CB_PIXELS, PIXELS_SIZE);
    tex[CS_PIXELS] = 254;
    for (b = 0; b < NBUNDLES; b++) {
        char p[1300];
        snprintf(p, sizeof p, "%s/%s", dir, bundles[b].rel);
        mkdirs_for(p);
        if (!write_bundle(p, src[b], &u[b])) { snprintf(why, cap, "can't write %s", p); goto out; }
    }
    ok = true;
out:
    for (b = 0; b < NBUNDLES; b++) free(src[b]), free(u[b].info), free(u[b].data);
    return ok;
}

// The game's sizes of the three files, as the stamp has them ("" when one can't be found)
static void game_stamp(char *out, size_t cap) {
    int l = snprintf(out, cap, "prompt bundles 1");
    for (int b = 0; b < NBUNDLES; b++) {
        char p[1300];
        struct stat st;
        uint64_t off, size;
        snprintf(p, sizeof p, "%s/%s", g_romfs_dir, bundles[b].rel);
        if (!stat(p, &st)) size = (uint64_t)st.st_size;
        else if (snprintf(p, sizeof p, "/%s", bundles[b].rel), !romfs_file_range(p, &off, &size)) { out[0] = 0; return; }
        l += snprintf(out + l, cap - (size_t)l, " %llu", (unsigned long long)size);
    }
}

const char *game_romfs_overlay(void) {
    static char dir[1100];
    char stamp_path[1200], want[256], have[256] = "", why[1400];
    snprintf(dir, sizeof dir, "%s/generated/prompt_bundles", rt_data_root());
    snprintf(stamp_path, sizeof stamp_path, "%s/stamp.txt", dir);
    game_stamp(want, sizeof want);
    if (!want[0]) { LOG("[goodjob] menu prompts: the game's bundles aren't there yet\n"); return NULL; }
    FILE *f = fopen(stamp_path, "r");
    if (f) {
        if (!fgets(have, sizeof have, f)) have[0] = 0;
        fclose(f);
        have[strcspn(have, "\n")] = 0;
    }
    bool made = !strcmp(have, want);
    for (int b = 0; made && b < NBUNDLES; b++) {  // (and still there: without one, B would get A's name)
        char p[1300];
        struct stat st;
        snprintf(p, sizeof p, "%s/%s", dir, bundles[b].rel);
        made = !stat(p, &st);
    }
    if (!made) {
        uint64_t t0 = plat_now_ns();
        remove(stamp_path);
        if (!make_copies(dir, why, sizeof why)) {
            LOG("[goodjob] menu prompts: kept as the game has them (%s)\n", why);
            return NULL;
        }
        if (!(f = fopen(stamp_path, "w")) || fprintf(f, "%s\n", want) < 0 || fclose(f)) {
            LOG("[goodjob] menu prompts: can't write %s\n", stamp_path);
            return NULL;
        }
        LOG("[goodjob] menu prompts: bundles copied with their own B picture (%llums)\n",
            (unsigned long long)((plat_now_ns() - t0) / 1000000));
    }
    g_prompt_bundles = true;
    return dir;
}
