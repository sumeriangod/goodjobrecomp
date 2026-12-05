// Exclusive pairs (runtime/cpu.h ldxp64/stxp64, ldxp32/stxp32: LDXP / STXP): a store-exclusive succeeds after its
// load-exclusive, fails when the memory changed in between or without a load. Build and run (x86-64 needs cx16):
//   zig cc -march=x86-64-v2 -Iruntime tools/test_excl_pair.c -o build/test_excl_pair && build/test_excl_pair
#include <stdio.h>

#include "cpu.h"

volatile int g_fnprof;
void fnprof_hit(uint64_t addr, uint64_t lr, uint64_t x0) { (void)addr, (void)lr, (void)x0; }

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void) {
    static Cpu c;
    _Alignas(16) uint64_t m[2] = {1, 2};
    uint64_t lo, hi;
    ldxp64(&c, (uint64_t)(uintptr_t)m, &lo, &hi);
    CHECK(lo == 1 && hi == 2);
    CHECK(stxp64(&c, (uint64_t)(uintptr_t)m, 3, 4) == 0);
    CHECK(m[0] == 3 && m[1] == 4);
    CHECK(stxp64(&c, (uint64_t)(uintptr_t)m, 5, 6) == 1);  // (no load-exclusive before it)
    ldxp64(&c, (uint64_t)(uintptr_t)m, &lo, &hi);
    m[1] = 9;  // (another thread's write)
    CHECK(stxp64(&c, (uint64_t)(uintptr_t)m, 7, 8) == 1);
    CHECK(m[0] == 3 && m[1] == 9);

    _Alignas(8) uint32_t w[2] = {10, 20};
    ldxp32(&c, (uint64_t)(uintptr_t)w, &lo, &hi);
    CHECK(lo == 10 && hi == 20);
    CHECK(stxp32(&c, (uint64_t)(uintptr_t)w, 11, 21) == 0);
    CHECK(w[0] == 11 && w[1] == 21);
    printf(failures ? "FAIL (%d)\n" : "ok\n", failures);
    return failures != 0;
}
