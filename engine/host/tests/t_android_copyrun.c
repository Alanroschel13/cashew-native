// runs of buffer <-> texture copies (engine/gfx/vk_android/vka_copyrun.h; vka_exec.c copy_bt, DM_VK_COPY_RUN)
#include <stdio.h>
#include "../../gfx/vk_android/vka_copyrun.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(void) {
    int im1, im2; vka_copyrun r = {0};
    vka_copyrun_ent a = {0x1000, 0x2000, &im1, 0, 0, 1};
    CHECK(!vka_copyrun_joins(&r, 0, &a), "nothing is owed: no run to join");
    vka_copyrun_add(&r, 0, &a);
    vka_copyrun_ent next = {0x2000, 0x3000, &im1, 0, 0, 1}, over = {0x1fff, 0x2800, &im2, 0, 0, 1};
    CHECK(vka_copyrun_joins(&r, 0, &next), "the same image read again into other bytes");
    CHECK(!vka_copyrun_joins(&r, 0, &over), "bytes a held copy writes");
    CHECK(!vka_copyrun_joins(&r, 1, &next), "the other direction");
    r.n = 0; vka_copyrun_add(&r, 1, &a);
    vka_copyrun_ent same = {0x9000, 0xa000, &im1, 0, 0, 1}, layer = {0x1000, 0x2000, &im1, 0, 1, 2}, level = {0x1000, 0x2000, &im1, 1, 0, 1}, other = {0x1000, 0x2000, &im2, 0, 0, 1}, all = {0x9000, 0xa000, &im1, 0, 0, UINT32_MAX};
    CHECK(!vka_copyrun_joins(&r, 1, &same) && !vka_copyrun_joins(&r, 1, &all), "texels a held copy writes");
    CHECK(vka_copyrun_joins(&r, 1, &layer) && vka_copyrun_joins(&r, 1, &level) && vka_copyrun_joins(&r, 1, &other), "another layer, level or image; the source may be read twice");
    r.n = 0;
    for (int i = 0; i < VKA_COPYRUN_N; i++) { vka_copyrun_ent e = {0x1000u * (unsigned)i, 0x1000u * (unsigned)i + 0x1000, &im1, 0, 0, 1}; if (i) CHECK(vka_copyrun_joins(&r, 0, &e), "copy %d", i); vka_copyrun_add(&r, 0, &e); }
    vka_copyrun_ent far = {0x1000000, 0x1001000, &im1, 0, 0, 1};
    CHECK(!vka_copyrun_joins(&r, 0, &far), "a full run ends");
    if (!fails) printf("copy runs: all checks passed\n");
    return fails != 0;
}
