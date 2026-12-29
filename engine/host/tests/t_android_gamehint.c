// The rules of the game threads' performance hint session (engine/gfx/vk_android/vka_gamehint.h)
#include "../../gfx/vk_android/vka_gamehint.h"
#include <stdio.h>
static int g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); g_bad++; } } while (0)
#define MS 1000000ull
int main(void) {
    CHECK(gh_stat_ticks("77 (a b) c) S 1 2 3 4 5 6 7 8 9 10 120 30 0 0 20 0") == 150);
    CHECK(!gh_stat_ticks("77 (x) S 1 2") && !gh_stat_ticks("77 (x)") && !gh_stat_ticks("") && !gh_stat_ticks(NULL) && !gh_stat_ticks("7 (x) S 1 2 3 4 5 6 7 8 9 10 ab 3"));
    CHECK(gh_pct(0) == 0 && gh_pct(-1) == 0 && gh_pct(5) == 30 && gh_pct(75) == 75 && gh_pct(400) == 100);
    CHECK(gh_guest("0x1001 main thr") && !gh_guest("RenderThread") && !gh_guest("vk-replay") && !gh_guest("0") && !gh_guest("") && !gh_guest(NULL));
    CHECK(gh_work(33 * MS, 20 * MS, 0, 1 * MS) == 12 * MS && gh_work(52 * MS, 0, 0, 0) == 52 * MS);
    CHECK(gh_work(10 * MS, 12 * MS, 0, 0) == 0 && gh_work(790 * MS, 0, 0, 0) == 0 && gh_work(0, 0, 0, 0) == 0);
    gh_use u[9] = {{10, 100 * MS}, {11, 900 * MS}, {12, 40 * MS}, {13, 700 * MS}, {14, 300 * MS}, {15, 200 * MS}, {16, 250 * MS}, {17, 260 * MS}, {18, 0}};
    gh_sort(u, 9); for (int i = 1; i < 9; i++) CHECK(u[i - 1].ns >= u[i].ns);
    int w[GH_MAX];
    int n = gh_pick(13, u, 9, 2000 * MS, w); CHECK(n == GH_MAX && w[0] == 13 && w[1] == 11 && w[2] == 14 && !gh_has(w + 1, n - 1, 13) && !gh_has(w, n, 12));
    CHECK(gh_pick(0, u, 9, 20000 * MS, w) == 0);   // none ran 5 % of it
    CHECK(gh_pick(7, u, 0, 2000 * MS, w) == 1 && w[0] == 7);
    int now[3] = {1, 2, 3}, want[2] = {1, 2}, more[2] = {1, 4}, alive[4] = {1, 2, 3, 4};
    CHECK(!gh_changed(now, 3, want, 2, alive, 4));   // 3 is quiet: it stays
    CHECK(gh_changed(now, 3, more, 2, alive, 4) && gh_changed(now, 3, want, 2, alive, 2) && !gh_changed(NULL, 0, NULL, 0, alive, 4));
    gh_late l = {0}; int said = 0; for (int i = 0; i < 90; i++) said += gh_late_step(&l, i < 30 || i % 3 == 0); CHECK(said == 1 && !l.n);
    printf(g_bad ? "gamehint: %d FAILED\n" : "gamehint: OK\n", g_bad);
    return g_bad != 0;
}
