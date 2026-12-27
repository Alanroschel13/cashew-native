// The part of its targets a render pass works on (DM_VK_RP_AREA_MIN, vka_draw.c rp_begin). Pure rules, header only; engine/host/tests/t_android_rparea.c tests them.
// A tiler loads and stores every tile of the render area, drawn on or not. Pokémon Sword draws its scene into a corner of 1920x1080 targets (960x540 at 50 %), and each of its
// passes, with the ones a pass split opens again, moved the whole target. What a pass needs is known only after its draws, so the draws' scissors of the passes before over the
// same targets decide: the first pass over a set of targets is whole, the ones after it cover the largest corner used lately. A draw outside it ends the pass and the next one
// is large enough, so the picture is the same either way
#ifndef VKA_RPAREA_H
#define VKA_RPAREA_H
#include <stdint.h>
enum { VKRA_N = 64, VKRA_WINDOW = 64, VKRA_ALIGN = 32 };
typedef struct { uint64_t key, at; uint32_t w, h, nw, nh, n; } vkra_ent;   // w, h: the corner to open; nw, nh: the largest used in this window of n passes
typedef struct { vkra_ent e[VKRA_N]; uint64_t clock; } vkra_tab;

static inline void vkra_clear_bounds(int64_t *x1, int64_t *y1, uint32_t fw, uint32_t fh,
                                     int whole, int32_t x, int32_t y, uint32_t w, uint32_t h) {
    int64_t right = (int64_t)x + w, bottom = (int64_t)y + h;
    if (whole || x < 0 || y < 0 || right > fw || bottom > fh) {
        *x1 = fw;
        *y1 = fh;
        return;
    }
    if (right > *x1) *x1 = right;
    if (bottom > *y1) *y1 = bottom;
}

static inline uint64_t vkra_mix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); return h ? h : 1; }
static inline vkra_ent *vkra_find(vkra_tab *t, uint64_t key) { for (int i = 0; i < VKRA_N; i++) if (t->e[i].key == key) return &t->e[i]; return 0; }
// A pass over key's targets ended with draws up to (w, h). Grows at once; shrinks after a whole window without a larger use (the scene's size changes, a menu closes)
static inline void vkra_note(vkra_tab *t, uint64_t key, uint32_t w, uint32_t h) {
    vkra_ent *e = vkra_find(t, key);
    if (!e) {
        e = &t->e[0]; for (int i = 1; i < VKRA_N && e->key; i++) if (!t->e[i].key || t->e[i].at < e->at) e = &t->e[i];
        *e = (vkra_ent){.key = key};
    }
    e->at = ++t->clock;
    if (w > e->nw) e->nw = w; if (h > e->nh) e->nh = h;
    if (w > e->w) e->w = w; if (h > e->h) e->h = h;
    if (++e->n >= VKRA_WINDOW) { e->w = e->nw; e->h = e->nh; e->nw = e->nh = e->n = 0; }
}
// The area to open for a draw with scissor corner (sw, sh) over fw x fh targets: 1 = (*aw, *ah), smaller than the targets; 0 = all of them (nothing known yet, or too
// little to gain: over three quarters). Whole tiles, so no tile is loaded for a part of it
static inline int vkra_pick(vkra_tab *t, uint64_t key, uint32_t fw, uint32_t fh, uint32_t sw, uint32_t sh, uint32_t *aw, uint32_t *ah) {
    *aw = fw; *ah = fh;
    const vkra_ent *e = vkra_find(t, key); if (!e) return 0;
    uint32_t w = e->w > sw ? e->w : sw, h = e->h > sh ? e->h : sh;
    if (!w || !h) return 0;
    w = w >= fw ? fw : (w + VKRA_ALIGN - 1) / VKRA_ALIGN * VKRA_ALIGN; h = h >= fh ? fh : (h + VKRA_ALIGN - 1) / VKRA_ALIGN * VKRA_ALIGN;
    if (w > fw) w = fw; if (h > fh) h = fh;
    if ((uint64_t)w * h * 4 > (uint64_t)fw * fh * 3) return 0;
    *aw = w; *ah = h; return 1;
}
#endif
