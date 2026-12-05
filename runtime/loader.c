// NSO loading, relocation, and symbol resolution.
#include <stdlib.h>
#include <errno.h>
#include <string.h>

#include "rt.h"
#include "gamelib.h"

Module g_modules[MAX_LOADED];
int g_nmodules;

enum { DT_NULL = 0, DT_PLTRELSZ = 2, DT_HASH = 4, DT_STRTAB = 5, DT_SYMTAB = 6, DT_RELA = 7, DT_RELASZ = 8,
       DT_JMPREL = 23, DT_INIT_ARRAY = 25, DT_FINI_ARRAY = 26, DT_INIT_ARRAYSZ = 27, DT_FINI_ARRAYSZ = 28 };
enum { R_ABS64 = 257, R_GLOB_DAT = 1025, R_JUMP_SLOT = 1026, R_RELATIVE = 1027 };

typedef struct { uint32_t name; uint8_t info, other; uint16_t shndx; uint64_t value, size; } Elf64Sym;
typedef struct { uint64_t off, info; int64_t addend; } Elf64Rela;

static Elf64Sym *sym(Module *m, uint64_t i) { return (Elf64Sym *)m->symtab + i; }
static const char *symname(Module *m, Elf64Sym *s) { return (const char *)(m->strtab + s->name); }

static uint32_t elf_hash(const char *name) {  // (the one DT_HASH tables are built with)
    uint32_t h = 0, g;
    for (const uint8_t *p = (const uint8_t *)name; *p; p++) {
        h = (h << 4) + *p;
        if ((g = h & 0xF0000000)) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

// m's DT_HASH table {nbucket, nchain, bucket[nbucket], chain[nchain]} if each symbol is on the chain of the bucket its
// name hashes to, once: a lookup through it finds what a scan of the whole table would. 0: not so.
static uint64_t usable_hash(Module *m, uint64_t addr) {
    const uint32_t *ht = (const uint32_t *)addr;
    uint32_t nb = ht[0], n = ht[1], seen = 0;
    if (!nb) return 0;
    for (uint32_t b = 0; b < nb; b++)
        for (uint32_t i = ht[2 + b]; i; i = ht[2 + nb + i])
            if (i >= n || ++seen >= n || elf_hash(symname(m, sym(m, i))) % nb != b) return 0;
    return seen == n - 1 ? addr : 0;
}

static size_t lz4_decompress(const uint8_t *src, size_t srclen, uint8_t *dst, size_t dstlen) {
    const uint8_t *s = src, *se = src + srclen;
    uint8_t *d = dst, *de = dst + dstlen;
    while (s < se) {
        uint8_t tok = *s++;
        size_t lit = tok >> 4;
        if (lit == 15) { uint8_t b; do { b = *s++; lit += b; } while (b == 255); }
        if (d + lit > de || s + lit > se) break;
        memcpy(d, s, lit);
        d += lit; s += lit;
        if (s >= se) break;
        size_t off = s[0] | (s[1] << 8);
        s += 2;
        size_t ml = tok & 15;
        if (ml == 15) { uint8_t b; do { b = *s++; ml += b; } while (b == 255); }
        ml += 4;
        uint8_t *m = d - off;
        if (m < dst || d + ml > de) break;
        while (ml--) *d++ = *m++;
    }
    return d - dst;
}

static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *p = malloc(*len);
    fread(p, 1, *len, f);
    fclose(f);
    return p;
}

// The module's MOD0 (its offset at base + 4) and dynamic section: its symbols, init and fini.
static void parse_dynamic(Module *m) {
    uint64_t base = m->base, mod = base + *(uint32_t *)(base + 4), hash = 0;
    m->dynamic = mod + *(int32_t *)(mod + 4);
    for (uint64_t *d = (uint64_t *)m->dynamic; d[0] != DT_NULL; d += 2) {
        switch (d[0]) {
        case DT_SYMTAB: m->symtab = base + d[1]; break;
        case DT_STRTAB: m->strtab = base + d[1]; break;
        case DT_HASH: m->nsyms = *(uint32_t *)(base + d[1] + 4), hash = base + d[1]; break;
        case 12: m->init = base + d[1]; break;  // DT_INIT
        case 13: m->fini = base + d[1]; break;  // DT_FINI
        case DT_INIT_ARRAY: m->init_array = base + d[1]; break;
        case DT_INIT_ARRAYSZ: m->init_array_sz = d[1]; break;
        case DT_FINI_ARRAY: m->fini_array = base + d[1]; break;
        case DT_FINI_ARRAYSZ: m->fini_array_sz = d[1]; break;
        }
    }
    m->hash = hash ? usable_hash(m, hash) : 0;
}

static void load_nso(Module *m, const char *path, uint64_t base) {
    size_t len;
    uint8_t *raw = read_file(path, &len);
    if (!raw) FATAL("cannot load %s: %s\n", path, strerror(errno));
    if (len < 0x100 || memcmp(raw, "NSO0", 4)) FATAL("cannot load %s: not an NSO\n", path);
    uint32_t flags = *(uint32_t *)(raw + 0xC);
    uint32_t seg[3][3];  // file_off, mem_off, size
    for (int i = 0; i < 3; i++) memcpy(seg[i], raw + 0x10 + i * 0x10, 12);
    uint32_t bss = *(uint32_t *)(raw + 0x3C);
    uint64_t size = (seg[2][1] + seg[2][2] + bss + 0x3FFF) & ~0x3FFFull;
    plat_commit(base, size);  // inside the guest window: zero-filled, read/write
    for (int i = 0; i < 3; i++) {
        uint32_t csize = *(uint32_t *)(raw + 0x60 + i * 4);
        uint8_t *dst = (uint8_t *)base + seg[i][1];
        if (flags & (1 << i)) {
            size_t got = lz4_decompress(raw + seg[i][0], csize, dst, seg[i][2]);
            if (got != seg[i][2]) FATAL("lz4 %s seg %d: %zu != %u\n", path, i, got, seg[i][2]);
        } else {
            memcpy(dst, raw + seg[i][0], seg[i][2]);
        }
    }
    free(raw);
    m->base = base;
    m->size = size;
    m->text_off = seg[0][1]; m->text_size = seg[0][2];
    m->ro_off = seg[1][1];   m->ro_size = seg[1][2];
    m->data_off = seg[2][1]; m->data_size = seg[2][2] + bss;
    parse_dynamic(m);
    LOG("loaded %-5s at %llx size %llx syms %llu\n", m->name, base, size, m->nsyms);
}

static bool defines(Module *m, uint64_t i, const char *name, bool global) {
    Elf64Sym *s = sym(m, i);
    return s->shndx && (!global || (s->info >> 4) != 0) && !strcmp(symname(m, s), name);
}

// The address of m's first symbol (in table order) named `name` and defined there, global or weak if `global`; 0:
// none. Through its hash table when usable: scanning every module's ~43000 symbols for each of an NRO's relocations
// froze the game for seconds whenever it loaded one (6-8 s for the board's on an older CPU).
static uint64_t find_in(Module *m, const char *name, uint32_t hash, bool global) {
    const uint32_t *ht = (const uint32_t *)m->hash;
    uint64_t first = 0;
    if (ht) {
        for (uint32_t i = ht[2 + hash % ht[0]]; i; i = ht[2 + ht[0] + i])  // (a chain needn't be in table order)
            if ((!first || i < first) && defines(m, i, name, global)) first = i;
    } else {
        for (uint64_t i = 1; i < m->nsyms && !first; i++)
            if (defines(m, i, name, global)) first = i;
    }
    return first ? m->base + sym(m, first)->value : 0;
}

uint64_t loader_find_symbol(const char *name) {
    uint32_t h = elf_hash(name);
    for (int mi = 0; mi < g_nmodules; mi++) {
        uint64_t a = find_in(&g_modules[mi], name, h, false);
        if (a) return a;
    }
    return 0;
}

const char *loader_symbol_at(uint64_t addr, uint64_t *offset) {
    const char *best = NULL;
    uint64_t best_addr = 0;
    for (int mi = 0; mi < g_nmodules; mi++) {
        Module *m = &g_modules[mi];
        if (addr < m->base || addr >= m->base + m->size) continue;
        for (uint64_t i = 1; i < m->nsyms; i++) {
            Elf64Sym *s = sym(m, i);
            uint64_t a = m->base + s->value;
            if (s->shndx && (s->info & 0xF) == 2 && a <= addr && a > best_addr) {
                best = symname(m, s);
                best_addr = a;
            }
        }
    }
    if (offset) *offset = addr - best_addr;
    return best;
}

// A global (or weak) definition of a symbol in a module loaded before `before` (load order: main, then the SDK); 0:
// none.
static uint64_t find_global_before(const Module *before, const char *name) {
    uint32_t h = elf_hash(name);
    for (Module *m = g_modules; m < before; m++) {
        uint64_t a = find_in(m, name, h, true);
        if (a) return a;
    }
    return 0;
}

// As the console's loader (rtld) does, a default-visibility symbol is looked up in load order even when the module
// defines it itself: main's strong definitions win over the SDK's weak ones. Those are operator new / delete (and a
// few identical template copies): the SDK's allocate from its own malloc heap, the game's from its sead heaps, and an
// SDK destructor deleting an object the game allocated (nn::ngc::ProfanityFilter's, from the World Maker / Worldbot's
// map objects) has to free it there; bound to the SDK's own, CentralHeap::Free got a pointer it doesn't own.
static uint64_t resolve(Module *m, uint32_t symidx) {
    Elf64Sym *s = sym(m, symidx);
    const char *name = symname(m, s);
    if (s->shndx) {
        uint64_t a = (s->info >> 4) != 0 && (s->other & 3) == 0 ? find_global_before(m, name) : 0;
        if (a && a != m->base + s->value) LOG("[loader] %s: %s bound to an earlier module's\n", m->name, name);
        return a ? a : m->base + s->value;
    }
    HostFn impl = hle_lookup_impl(name);
    if (impl) return hle_register(name, impl);  // host implementation wins over the guest SDK's
    uint64_t a = loader_find_symbol(name);
    if (a) return a;
    if ((s->info >> 4) == 2) return 0;  // weak undefined
    return hle_register(name, NULL);
}

static void relocate(Module *m) {
    uint64_t rela = 0, relasz = 0, jmprel = 0, pltsz = 0;
    for (uint64_t *d = (uint64_t *)m->dynamic; d[0] != DT_NULL; d += 2) {
        if (d[0] == DT_RELA) rela = m->base + d[1];
        if (d[0] == DT_RELASZ) relasz = d[1];
        if (d[0] == DT_JMPREL) jmprel = m->base + d[1];
        if (d[0] == DT_PLTRELSZ) pltsz = d[1];
    }
    int unresolved = 0;
    for (int pass = 0; pass < 2; pass++) {
        Elf64Rela *r = (Elf64Rela *)(pass ? jmprel : rela);
        uint64_t n = (pass ? pltsz : relasz) / sizeof(Elf64Rela);
        for (uint64_t i = 0; i < n; i++) {
            uint64_t *where = (uint64_t *)(m->base + r[i].off);
            uint32_t type = (uint32_t)r[i].info, si = r[i].info >> 32;
            switch (type) {
            case R_RELATIVE: *where = m->base + r[i].addend; break;
            case R_ABS64:
            case R_GLOB_DAT:
            case R_JUMP_SLOT: {
                uint64_t s = resolve(m, si);
                *where = s ? s + r[i].addend : 0;
                if (s >= HLE_BASE && s < HLE_BASE + HLE_SIZE) unresolved++;
                break;
            }
            default: FATAL("%s: reloc type %u\n", m->name, type);
            }
        }
    }
    LOG("relocated %-5s (%d imports bound to host stubs)\n", m->name, unresolved);
}

void loader_load(const char *exefs) {
    char path[1024];
#define X(n) #n,
    static const char *const names[] = {GAME_MODULES_X};
#undef X
    _Static_assert(sizeof names / sizeof *names <= MAX_MODULES, "GAME_MODULES: too many modules");
    for (unsigned i = 0; i < sizeof names / sizeof *names; i++) {
        Module *m = &g_modules[g_nmodules++];
        m->name = names[i];
        snprintf(path, sizeof path, "%s/%s", exefs, m->name);
        load_nso(m, path, MODULE_BASE(i));
        if (m->size > MODULE_SLOT)  // (it would overlap the next module: Makefile MODULE_SLOT)
            FATAL("module %s is %llx bytes, more than its %llx-byte slot\n", m->name, (unsigned long long)m->size,
                  (unsigned long long)MODULE_SLOT);
    }
    for (int i = 0; i < g_nmodules; i++) relocate(&g_modules[i]);
}

Module *loader_load_nro(const char *name, uint64_t base, const uint8_t *img) {
    Module *m = NULL;
    for (int i = 0; i < g_nmodules; i++)
        if (g_modules[i].base == base) m = &g_modules[i];  // loaded before: its entry again
    bool fresh = !m;
    if (fresh && g_nmodules == MAX_LOADED) FATAL("%s: too many modules loaded\n", name);
    if (fresh) m = &g_modules[g_nmodules];
    uint32_t seg[3][2], file_size, bss;  // {offset, size} of text, ro, data: an NRO's file offsets are its memory's
    memcpy(seg, img + 0x20, sizeof seg);
    memcpy(&file_size, img + 0x18, 4);
    memcpy(&bss, img + 0x38, 4);
    uint64_t size = (seg[2][0] + seg[2][1] + bss + 0xFFFull) & ~0xFFFull;
    if (size > NRO_SLOT || file_size > size) FATAL("%s: %llx bytes, more than its slot\n", name, size);
    plat_commit(base, size);
    memset((void *)base, 0, size);  // (its bss, and a reload's leftovers)
    memcpy((void *)base, img, file_size);
    memset(m, 0, sizeof *m);
    m->name = name;
    m->base = base;
    m->size = size;
    m->text_off = seg[0][0]; m->text_size = seg[0][1];
    m->ro_off = seg[1][0];   m->ro_size = seg[1][1];
    m->data_off = seg[2][0]; m->data_size = seg[2][1] + bss;
    parse_dynamic(m);
    if (fresh) g_nmodules++, kernel_add_module_regions(m);
    relocate(m);
    LOG("loaded NRO %s at %llx size %llx syms %llu\n", name, base, size, m->nsyms);
    return m;
}

void loader_hide(Module *m) { m->nsyms = 0, m->hash = 0; }
