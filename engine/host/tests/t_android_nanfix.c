// The NaN fix of pixel shaders (engine/gfx/vk_android/vka_nanfix.h): which stores and reads it rewrites (a module written by hand below), that integer outputs, other
// shaders and damaged words are left alone, and validation of each result when spirv-val is on the PATH. DM_VK_SPV_DIR=<folder of .spv pixel modules>: each of those too
#include "../../gfx/vk_android/vka_nanfix.h"
#include <dirent.h>
#include <stdio.h>
#include <unistd.h>
static int g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); g_bad++; } } while (0)
static int valid(const uint32_t *w, size_t n) {
    static int have = -1; if (have < 0) have = system("spirv-val --version >/dev/null 2>&1") == 0;
    if (!have) return 1;
    char p[64], cmd[128]; snprintf(p, sizeof p, "/tmp/t_nanfix_%d.spv", (int)getpid());
    FILE *f = fopen(p, "wb"); if (!f) return 0;
    fwrite(w, 4, n, f); fclose(f); snprintf(cmd, sizeof cmd, "spirv-val --target-env vulkan1.1 %s", p); int r = system(cmd); remove(p); return r == 0;
}
static int count(const uint32_t *w, size_t n, uint32_t op, uint32_t ext) {
    int c = 0; for (size_t i = 5; i < n; i += w[i] >> 16) { if (!(w[i] >> 16)) return -1; c += (w[i] & 0xffff) == op && (!ext || w[i + 4] == ext); } return c;
}
#define I(op, n) ((uint32_t)(n) << 16 | (op))
// a sampled image read stored whole to output 0 (vec4), its x to output 1's y through a chain, and a uint output 2
static const uint32_t FS[] = {
    0x07230203, 0x00010300, 0, 40, 0,
    I(17, 2), 1, I(11, 6), 1, 0x4C534C47, 0x6474732E, 0x3035342E, 0, I(14, 3), 0, 1,
    I(15, 10), 4, 2, 0x6E69616D, 0, 20, 21, 22, 23, 24, I(16, 3), 2, 7,
    I(71, 4), 20, 30, 0, I(71, 4), 21, 30, 1, I(71, 4), 22, 30, 2, I(71, 4), 23, 30, 0, I(71, 4), 24, 30, 3, I(71, 4), 25, 33, 0, I(71, 4), 25, 34, 0,
    I(19, 2), 3, I(33, 3), 4, 3, I(22, 3), 5, 32, I(23, 4), 6, 5, 4, I(23, 4), 7, 5, 2, I(21, 4), 8, 32, 0,
    I(32, 4), 9, 3, 6, I(32, 4), 10, 3, 5, I(32, 4), 11, 3, 8, I(32, 4), 12, 1, 7,
    I(25, 9), 13, 5, 1, 0, 0, 0, 1, 0, I(27, 3), 14, 13, I(32, 4), 15, 0, 14, I(43, 4), 8, 16, 1,
    I(59, 4), 9, 20, 3, I(59, 4), 9, 21, 3, I(59, 4), 11, 22, 3, I(59, 4), 12, 23, 1, I(59, 4), 10, 24, 3, I(59, 4), 15, 25, 0,
    I(54, 5), 3, 2, 0, 4, I(248, 2), 17, I(61, 4), 7, 26, 23, I(61, 4), 14, 27, 25, I(87, 5), 6, 28, 27, 26,
    I(62, 3), 20, 28, I(81, 5), 5, 29, 28, 0, I(65, 5), 10, 30, 21, 16, I(62, 3), 30, 29, I(62, 3), 22, 16, I(62, 3), 24, 29, I(253, 1), I(56, 1)};
int main(void) {
    size_t n = sizeof FS / 4, on = 0; uint32_t *o;
    CHECK(vka_nanfix_mask(-1) == 0 && vka_nanfix_mask(0) == 0 && vka_nanfix_mask(1) == 1 && vka_nanfix_mask(2) == 3);
    CHECK(valid(FS, n)); CHECK(!vka_spv_nanfix(FS, n, 0, &on));
    o = vka_spv_nanfix(FS, n, VKA_NANFIX_OUT, &on); CHECK(o && valid(o, on));
    if (o) CHECK(count(o, on, 12, 81) == 3 && count(o, on, 62, 0) == 4 && count(o, on, 12, 80) == 3);   // the vec4, the chained component and output 3, not the uint
    free(o);
    o = vka_spv_nanfix(FS, n, VKA_NANFIX_TEX, &on); CHECK(o && valid(o, on)); if (o) CHECK(count(o, on, 12, 81) == 1); free(o);
    o = vka_spv_nanfix(FS, n, 3, &on); CHECK(o && valid(o, on)); if (o) CHECK(count(o, on, 12, 81) == 4); free(o);
    for (size_t cut = 0; cut < n; cut++) {   // cut short: no read past the end (a heap copy, ASan)
        uint32_t *c = malloc(4 * cut + 1); memcpy(c, FS, 4 * cut); free(vka_spv_nanfix(c, cut, 3, &on)); free(c);
    }
    const char *dir = getenv("DM_VK_SPV_DIR"); DIR *d = dir ? opendir(dir) : NULL; struct dirent *e; int nf = 0;
    while (d && (e = readdir(d))) {
        size_t l = strlen(e->d_name); if (l < 5 || strcmp(e->d_name + l - 4, ".spv")) continue;
        char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name); FILE *f = fopen(p, "rb"); if (!f) continue;
        uint32_t *w = malloc(16 << 20); size_t k = fread(w, 4, 4 << 20, f); fclose(f);
        o = vka_spv_nanfix(w, k, 3, &on); if (o) { nf++; if (!valid(o, on)) { printf("%s: ", e->d_name); CHECK(!"valid"); } } free(o); free(w);
    }
    if (d) closedir(d);
    if (g_bad) printf("nanfix: %d FAILED\n", g_bad); else printf("nanfix: outputs, texture reads and cut modules OK (%d modules from DM_VK_SPV_DIR)\n", nf);
    return g_bad != 0;
}
