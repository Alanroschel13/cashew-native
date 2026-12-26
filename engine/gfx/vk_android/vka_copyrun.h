// Runs of buffer <-> texture copies (DM_VK_COPY_RUN; vka_exec.c copy_bt)
// Every such copy was followed by a full barrier (all commands to all commands), which on a tiler empties the whole GPU: a city of Pokemon Sword makes 62 of them one after
// another a frame. The barrier a copy owes is held while the next records are copies of the same direction that touch nothing the held ones wrote or read, and made once before
// anything else. Copies out of textures: the buffers they write must not overlap. Copies into textures: each into another image, or another level or layer of one.
// Free of Vulkan. Tested by engine/host/tests/t_android_copyrun.c
#ifndef VKA_COPYRUN_H
#define VKA_COPYRUN_H
#include <stdint.h>

#define VKA_COPYRUN_N 32
typedef struct { uint64_t lo, hi; const void *im; uint32_t lv, l0, l1; } vka_copyrun_ent;   // the buffer's bytes; the image, its level and layers [l0, l1)
typedef struct { int n, to_tex; vka_copyrun_ent e[VKA_COPYRUN_N]; } vka_copyrun;   // n: copies whose barrier is owed

// 1: the copy may be recorded with the owed barrier still not made; 0: it needs the barrier first
static inline int vka_copyrun_joins(const vka_copyrun *r, int to_tex, const vka_copyrun_ent *c) {
    if (!r->n || r->n == VKA_COPYRUN_N || r->to_tex != to_tex) return 0;
    for (int i = 0; i < r->n; i++) {
        const vka_copyrun_ent *e = &r->e[i];
        if (to_tex ? e->im == c->im && e->lv == c->lv && e->l0 < c->l1 && c->l0 < e->l1 : e->lo < c->hi && c->lo < e->hi) return 0;
    }
    return 1;
}
static inline void vka_copyrun_add(vka_copyrun *r, int to_tex, const vka_copyrun_ent *c) { r->to_tex = to_tex; r->e[r->n++] = *c; }   // (after joins said 1, or with n = 0)
#endif
