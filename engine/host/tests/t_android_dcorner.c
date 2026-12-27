// vka_dcorner.h: a copy over the drawn corner leaves the destination as a whole copy would, against a model of the texels
#include "../../gfx/vk_android/vka_dcorner.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
enum { W = 256, H = 128, N = 3 };
typedef struct { float z; uint8_t s; } tx;
static tx a[N][H][W], want[H][W]; static vkdc d[N];
static void draw(int i, int w, int h) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (rand() & 1) { a[i][y][x].z = (float)(rand() & 255) / 256; a[i][y][x].s = (uint8_t)rand(); } }
int main(void) {
    uint32_t w, h; int parts = 0, wholes = 0;
    uint64_t generation = 0;
    srand(7);
    for (int i = 0; i < N; i++) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) a[i][y][x] = (tx){(float)(rand() & 7), (uint8_t)rand()};   // unknown at first
    for (int step = 0; step < 20000; step++) {
        int i = rand() % N, j = (i + 1 + rand() % (N - 1)) % N, op = rand() % 8;
        if (op < 2) {   // a whole clear, of one aspect at times
            uint8_t asp = (uint8_t)(rand() % 4 ? 3 : 1 + rand() % 2); float z = rand() % 5 ? (float)(rand() % 2) : 0.3f; uint8_t s = (uint8_t)(rand() % 2);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { if (asp & 1) a[i][y][x].z = z; if (asp & 2) a[i][y][x].s = s; }
            vkdc_clear(&d[i], (uint64_t)i + 1, asp, 3, z, s);
        } else if (op < 5) { int cw = 1 + rand() % (rand() % 6 ? W / 2 : W), ch = 1 + rand() % (rand() % 6 ? H / 2 : H); draw(i, cw, ch); vkdc_grow(&d[i], (uint32_t)cw, (uint32_t)ch); }
        else if (op == 5 && !(rand() % 6)) { draw(i, W, H); d[i].asp = 0; }   // a write from elsewhere
        else {
            memcpy(want, a[i], sizeof want);
            int part = vkdc_copy(&d[i], (uint64_t)i + 1, &d[j], (uint64_t)j + 1, 3, W, H, &w, &h);
            vkdc_snapshot(&d[i], i + 1, &d[j], j + 1, W, H, rand() % 40 ? 0 : generation, &generation);
            assert(w && h && w <= W && h <= H && (part || (w == W && h == H)));
            for (uint32_t y = 0; y < h; y++) memcpy(a[j][y], a[i][y], w * sizeof(tx));
            assert(!memcmp(want, a[j], sizeof want));
            if (part) parts++; else wholes++;
        }
    }
    assert(parts > 500 && wholes > 500);
    // the image was made again (another VkImage): nothing is known of it
    memset(d, 0, sizeof d); vkdc_clear(&d[0], 1, 3, 3, 1, 0); vkdc_clear(&d[1], 2, 3, 3, 1, 0);
    assert(vkdc_copy(&d[0], 1, &d[1], 2, 3, W, H, &w, &h) == 1);
    assert(vkdc_copy(&d[0], 9, &d[1], 2, 3, W, H, &w, &h) == 0 && !d[1].asp);
    // depth without stencil
    memset(d, 0, sizeof d); vkdc_clear(&d[0], 1, 1, 1, 0, 0); vkdc_clear(&d[1], 2, 1, 1, 0, 0); vkdc_grow(&d[0], 960, 540);
    assert(vkdc_copy(&d[0], 1, &d[1], 2, 1, 1920, 1080, &w, &h) == 1 && w == 992 && h == 544);
    // A full copy of unknown contents establishes equality, not a clear value.
    memset(d, 0, sizeof d);
    vkdc_snapshot(&d[0], 1, &d[1], 2, 1920, 1080, 0, &generation);
    vkdc_grow(&d[0], 960, 540);
    vkdc_grow(&d[1], 320, 600);
    assert(vkdc_copy(&d[0], 1, &d[1], 2, 3, 1920, 1080, &w, &h) && w == 992 && h == 608);
    vkdc_clear(&d[0], 1, 1, 3, 1, 0);
    assert(!vkdc_copy(&d[0], 1, &d[1], 2, 3, 1920, 1080, &w, &h));
    vkdc_snapshot(&d[0], 1, &d[1], 2, 1920, 1080, 0, &generation);
    d[1].asp = 0;
    assert(!vkdc_copy(&d[0], 1, &d[1], 2, 3, 1920, 1080, &w, &h));
    assert(!vkdc_copy(&d[0], 9, &d[1], 2, 3, 1920, 1080, &w, &h));
    // Sword's city: a frame clears and draws the scene's corner of depth 0 and copies it to two others, one of them on, and to a third. A full-screen start must not last
    { vkdc c[4]; uint64_t floor = 0; int late = 0, n = 0; double px = 0; memset(c, 0, sizeof c); generation = 0;
      static const int from[4] = {0, 0, 2, 0}, to[4] = {1, 2, 1, 3};
      for (int f = 0; f < 1200; f++) {
          if (f % 512 == 0) floor = generation;
          uint32_t sw = f < 3 ? 1920 : f < 300 ? 1344 : 960, sh = f < 3 ? 1080 : f < 300 ? 768 : 544;
          for (int k = 0; k < 4; k++) {
              vkdc_grow(&c[0], sw, sh);
              int p = vkdc_copy(&c[from[k]], from[k] + 1, &c[to[k]], to[k] + 1, 3, 1920, 1080, &w, &h);
              vkdc_snapshot(&c[from[k]], from[k] + 1, &c[to[k]], to[k] + 1, 1920, 1080, floor, &generation);
              if (f >= 520 && f < 1000) { late += p; n++; px += (double)w * h; }
          }
      }
      assert(late == n && px / n < 0.3 * 1920 * 1080); }
    printf("depth corner tests passed (%d part, %d whole copies)\n", parts, wholes);
    return 0;
}
