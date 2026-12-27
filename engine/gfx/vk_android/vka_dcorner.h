// What a depth texture holds outside its drawn corner (DM_VK_DEPTH_PART, vka_exec.c copy_t2t). Pure rules, header only; engine/host/tests/t_android_dcorner.c tests them.
// Pokémon Sword copies its 1920x1080 depth texture five times a frame, 0.5 to 0.7 ms each on a Mali-G615, with the scene drawn into 960x540 of it. After a whole clear every
// texel outside what was drawn since is the clear value, so a copy between two textures with the same value outside needs only the larger of the two corners.
// Nothing is assumed: a write that does not come through these rules drops the state (vka_img_written, the uploads), and the next copy is whole
#ifndef VKA_DCORNER_H
#define VKA_DCORNER_H
#include <stdint.h>
#include <string.h>
enum { VKDC_ALIGN = 32 };
typedef struct {
    uint64_t img;
    // Mutually exclusive: a shared snapshot or explicit depth and stencil clear values.
    union { struct { float z; uint32_t s; }; uint64_t snapshot; };
    uint32_t w, h;
    uint8_t asp;
} vkdc;
_Static_assert(sizeof(void *) != 8 || sizeof(vkdc) == 32, "depth tracking must fit vka_img");

// Equal snapshot IDs mean identical texels outside the union of the dirty rectangles.
// Use asp itself as the validity tag so every existing asp=0 invalidation also drops the ID.
enum { VKDC_SNAPSHOT = 128 };
static inline int vkdc_known(const vkdc *d, uint64_t img, uint8_t all) { return all && d->asp == all && d->img == img; }
// A clear of the whole texture, of aspects asp (1 = depth, 2 = stencil, as `all` names them). A depth of 0 or 1 only: any other could round differently on another clear path
static inline void vkdc_clear(vkdc *d, uint64_t img, uint8_t asp, uint8_t all, float z, uint32_t s) {
    if (d->img != img || d->asp == VKDC_SNAPSHOT) { memset(d, 0, sizeof *d); d->img = img; }
    if (!d->asp || (asp & all) == all) d->w = d->h = 0;
    d->asp = (uint8_t)((d->asp | asp) & all);
    if (asp & 1) { d->z = z; if (z != 0 && z != 1) d->asp &= (uint8_t)~1u; }
    if (asp & 2) d->s = s;
}
static inline void vkdc_grow(vkdc *d, uint32_t x1, uint32_t y1) { if (x1 > d->w) d->w = x1; if (y1 > d->h) d->h = y1; }
// A copy of the whole of src over dst (both fw x fh): 1 = the corner (*w, *h) is enough, 0 = all of it. dst then holds what src does
static inline int vkdc_copy(const vkdc *src, uint64_t simg, vkdc *dst, uint64_t dimg, uint8_t all, uint32_t fw, uint32_t fh, uint32_t *w, uint32_t *h) {
    *w = fw; *h = fh;
    int part = 0;
    int shared = all && src->asp == VKDC_SNAPSHOT && src->img == simg && src->snapshot;
    int same = shared && dst->asp == VKDC_SNAPSHOT && dst->img == dimg && src->snapshot == dst->snapshot;
    if (!shared && !vkdc_known(src, simg, all)) { memset(dst, 0, sizeof *dst); return 0; }
    if (same || (!shared && vkdc_known(dst, dimg, all) && (!(all & 1) || dst->z == src->z) && (!(all & 2) || dst->s == src->s))) {
        uint32_t cw = src->w > dst->w ? src->w : dst->w, ch = src->h > dst->h ? src->h : dst->h;
        cw = cw >= fw ? fw : (cw / VKDC_ALIGN + 1) * VKDC_ALIGN; ch = ch >= fh ? fh : (ch / VKDC_ALIGN + 1) * VKDC_ALIGN;   // whole tiles, never empty
        if (cw > fw) cw = fw; if (ch > fh) ch = fh;
        if ((uint64_t)cw * ch * 4 <= (uint64_t)fw * fh * 3) { *w = cw; *h = ch; part = 1; }
    }
    *dst = *src; dst->img = dimg;
    return part;
}
// After a verified copy of all of src over dst (whole, or the corner vkdc_copy gave): the two are equal texel by texel, so they may start a new snapshot with nothing drawn since.
// They do when nothing was known, when the corner grew too large to be of use (one full-screen draw would keep every later copy whole), and when the snapshot is from before
// `floor` (a corner only grows: the scene at 70 % once, then at 50 %). Else they keep what they have: other copies of the same source still compare with it
static inline void vkdc_snapshot(vkdc *src, uint64_t si, vkdc *dst, uint64_t di, uint32_t fw, uint32_t fh, uint64_t floor, uint64_t *seq) {
    if (!si || !di || si == di || *seq == UINT64_MAX) return;
    int large = (uint64_t)src->w * src->h * 4 > (uint64_t)fw * fh * 3, old = src->asp == VKDC_SNAPSHOT && src->snapshot <= floor;
    if (dst->asp && !large && !old) return;
    *src = (vkdc){.img = si, .asp = VKDC_SNAPSHOT, .snapshot = ++*seq};
    *dst = *src;
    dst->img = di;
}
#endif
