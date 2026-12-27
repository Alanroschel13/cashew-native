// The render area learned from the passes before (engine/gfx/vk_android/vka_rparea.h)
#include "../../gfx/vk_android/vka_rparea.h"
#include <stdio.h>
static int g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); g_bad++; } } while (0)
int main(void) {
    static vkra_tab t; uint32_t w, h; uint64_t k = vkra_mix(vkra_mix(0, 122), 129), k2 = vkra_mix(vkra_mix(0, 129), 122);
    int64_t x = 960, y = 540;
    vkra_clear_bounds(&x, &y, 1920, 1080, 0, 80, 40, 960, 500);
    CHECK(x == 1040 && y == 540);
    vkra_clear_bounds(&x, &y, 1920, 1080, 0, 0, 200, 480, 520);
    CHECK(x == 1040 && y == 720);
    vkra_clear_bounds(&x, &y, 1920, 1080, 0, 1, 1, UINT32_MAX, 10);
    CHECK(x == 1920 && y == 1080);
    x = y = 1;
    vkra_clear_bounds(&x, &y, 1920, 1080, 1, 0, 0, 480, 270);
    CHECK(x == 1920 && y == 1080);
    CHECK(k && k2 && k != k2);
    CHECK(!vkra_pick(&t, k, 1920, 1080, 960, 540, &w, &h) && w == 1920 && h == 1080);   // nothing known: whole
    vkra_note(&t, k, 960, 540);
    CHECK(vkra_pick(&t, k, 1920, 1080, 960, 540, &w, &h) && w == 960 && h == 544);      // whole tiles
    CHECK(vkra_pick(&t, k, 1920, 1080, 100, 100, &w, &h) && w == 960 && h == 544);      // a small first draw still opens what the pass will need
    CHECK(vkra_pick(&t, k, 1920, 1080, 1000, 540, &w, &h) && w == 1024);                // this draw needs more
    CHECK(!vkra_pick(&t, k, 1920, 1080, 1920, 1080, &w, &h) && w == 1920 && h == 1080);
    CHECK(!vkra_pick(&t, k2, 1920, 1080, 960, 540, &w, &h));                            // other targets know nothing of it
    vkra_note(&t, k, 1920, 1080);                                                       // a menu over everything: whole from now on
    CHECK(!vkra_pick(&t, k, 1920, 1080, 960, 540, &w, &h));
    for (int i = 0; i < VKRA_WINDOW - 2; i++) vkra_note(&t, k, 960, 540);
    CHECK(!vkra_pick(&t, k, 1920, 1080, 960, 540, &w, &h));                             // this window had a whole pass
    for (int i = 0; i < VKRA_WINDOW; i++) vkra_note(&t, k, 960, 540);
    CHECK(vkra_pick(&t, k, 1920, 1080, 960, 540, &w, &h) && w == 960 && h == 544);      // the next one had none
    vkra_note(&t, k2, 0, 0); CHECK(!vkra_pick(&t, k2, 1920, 1080, 0, 0, &w, &h));       // a pass without a visible draw says nothing
    vkra_note(&t, 7, 1700, 1000); CHECK(!vkra_pick(&t, 7, 1920, 1080, 10, 10, &w, &h)); // too little to gain
    vkra_note(&t, 8, 1910, 500); CHECK(vkra_pick(&t, 8, 1920, 1080, 10, 10, &w, &h) && w == 1920 && h == 512);
    for (uint64_t i = 100; i < 100 + 2 * VKRA_N; i++) { vkra_note(&t, i, 64, 64); vkra_note(&t, k, 960, 540); }   // the table fills: what is in use stays
    CHECK(vkra_pick(&t, k, 1920, 1080, 1, 1, &w, &h) && !vkra_find(&t, 100));
    printf(g_bad ? "rparea: %d FAILED\n" : "rparea: OK\n", g_bad);
    return g_bad != 0;
}
