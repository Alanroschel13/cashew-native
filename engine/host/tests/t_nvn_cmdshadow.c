// command records in the host's own memory (engine/gfx/nvn/nvn_cmdshadow.h; nvn_cmdmem.c cmdshadow_grant, DM_NVN_CMD_SHADOW)
#include <stdio.h>
#include <string.h>
#include "../../gfx/nvn/nvn_cmdshadow.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    static nvn_cmdshadow s; const uintptr_t A = 0x409bb7c000u; const size_t AN = 0xd800000;   // Pokemon Sword's pool
    uint8_t *p = nvn_cmdshadow_at(&s, A, AN, A + 0x1238, 0x10000), *q = nvn_cmdshadow_at(&s, A, AN, A + 0x11238, 0x100);
    CHECK(p && q && q == p + 0x10000 && s.n == 1, "grants of one pool keep their distance");
    CHECK(!(((uintptr_t)p ^ (A + 0x1238)) & 0xfff), "a record keeps its place in the page");
    memset(p, 0x5a, 0x10000);
    CHECK(s.touched == 2 * CMDSHADOW_BLOCK, "two blocks, got %zu", s.touched);
    CHECK(nvn_cmdshadow_at(&s, A, AN, A + 0x1238, 0x10000) == p && p[5] == 0x5a && s.touched == 2 * CMDSHADOW_BLOCK, "the same bytes given again are the same shadow, and cost nothing more");
    CHECK(nvn_cmdshadow_at(&s, A, AN, A + AN - 64, 64) && !nvn_cmdshadow_at(&s, A, AN, A + AN - 64, 65) && !nvn_cmdshadow_at(&s, A, AN, A - 8, 64) && !nvn_cmdshadow_at(&s, A, AN, A, 0), "the pool's bounds");
    // the pool finalized, a smaller one made in its place: the shadow is taken over, never unmapped
    CHECK(nvn_cmdshadow_at(&s, A + 0x1000, 0x20000, A + 0x1238, 64) == p && s.n == 1, "a pool inside a known range");
    // one that overlaps it but reaches past its end has its own; the host-lent segments of both are found by the guest range
    uintptr_t B = A + AN - 0x10000; uint8_t *b = nvn_cmdshadow_at(&s, B, 0x40000, B + 0x20000, 64);
    CHECK(b && s.n == 2, "a pool past the end of a known range");
    uintptr_t lo, hi;
    CHECK(nvn_cmdshadow_range(&s, 0, B - 16, B + 0x20000, &lo, &hi) && lo == (uintptr_t)s.e[0].mem + AN - 0x10010 && hi == (uintptr_t)s.e[0].mem + AN, "the range is cut at the pool's end");
    CHECK(nvn_cmdshadow_range(&s, 1, B + 0x20000, B + 0x20040, &lo, &hi) && lo == (uintptr_t)b && hi == lo + 64, "and found in the second one");
    CHECK(!nvn_cmdshadow_range(&s, 0, B + 0x20000, B + 0x20040, &lo, &hi), "outside the first");
    // the bound on touched memory: the grant past it stays in the pool, one inside what is touched still has its shadow
    CHECK(!nvn_cmdshadow_at(&s, A, AN, A, CMDSHADOW_MAX + 1), "over the bound");
    CHECK(nvn_cmdshadow_at(&s, A, AN, A + 0x1238, 64) == p, "a refused grant costs nothing");
    for (int i = 0; i < CMDSHADOW_N + 4; i++) nvn_cmdshadow_at(&s, 0x1000000u * (unsigned)(i + 1), 0x1000, 0x1000000u * (unsigned)(i + 1), 64);
    CHECK(s.n == CMDSHADOW_N, "the table is bounded");
    if (!fails) printf("command memory shadows: all checks passed\n");
    return fails != 0;
}
