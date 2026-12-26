// faces of a cube map drawn in one pass (engine/gfx/vk_android/vka_layer.h; vka_draw.c lay_next, DM_VK_LAYERED)
#include <stdio.h>
#include <string.h>
#include "../../gfx/vk_android/vka_layer.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { p_set_rt r; tex_t t[2]; } rec_t;   // a SetRenderTargets record: its own copy of the texture object behind it (nvn_record.c tex_snap)
static void rec(rec_t *o, uint64_t serial, int level, int layer) {
    memset(o, 0, sizeof *o);
    o->t[0].serial = serial; o->r.n = 1; o->r.color[0] = &o->t[0]; o->r.has_cview[0] = 1;
    view_t *v = &o->r.cview[0]; v->set_layers = 1; v->min_layer = (uint16_t)layer; v->nlayers = 1; v->set_levels = 1; v->base_level = (uint8_t)level; v->nlevels = 1;
}

int main(void) {
    static rec_t f[2][8][6]; int passes = 0;   // Pokemon Sword: two cubes, 8 levels, 6 faces, one draw each
    const rec_t *open = NULL;
    for (int c = 0; c < 2; c++) for (int l = 0; l < 8; l++) for (int k = 0; k < 6; k++) {
        rec_t *o = &f[c][l][k]; rec(o, 100u + (unsigned)c, l, k);
        CHECK(vkly_rt_ok(&o->r, 1), "one layer alone");
        if (!open || !vkly_next(&o->r, 1, &open->r, open->t[0].serial, 6)) passes++;
        open = o;
    }
    CHECK(passes == 16, "96 faces in a pass a level: 16, got %d", passes);
    rec_t a, b; rec(&a, 7, 2, 0);
    rec(&b, 7, 2, 0); CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "the same layer is no other layer");
    rec(&b, 7, 3, 1); CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "another level");
    rec(&b, 8, 2, 1); CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "another texture");
    rec(&b, 7, 2, 6); CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "a layer the pass has not");
    rec(&b, 7, 2, 1); b.r.cview[0].set_format = 1; b.r.cview[0].format = 5; CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "another format");
    rec(&b, 7, 2, 1); b.r.depth = &b.t[1]; CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "a depth target");
    rec(&b, 7, 2, 1); b.r.cview[0].nlayers = 2; CHECK(!vkly_next(&b.r, 1, &a.r, 7, 6), "two layers at once");
    rec(&b, 7, 2, 1); CHECK(!vkly_next(&b.r, 0, &a.r, 7, 6) && vkly_next(&b.r, 1, &a.r, 7, 6), "no targets / the next face");
    rec(&a, 0, 2, 0); rec(&b, 0, 2, 1); CHECK(!vkly_next(&b.r, 1, &a.r, 0, 6), "a texture without a serial is never known to be the same");
    if (!fails) printf("layered passes: all checks passed\n");
    return fails != 0;
}
