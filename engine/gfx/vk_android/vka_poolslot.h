// What each slot of the pool tables holds (vka_tex_desc.c "What each slot of the pool tables holds"): a slot is written only when the view it would get differs from the one it
// holds, judged by the view handle and its image's serial (a view handle may be reused once its image is gone; a serial never is). Pure C, no Vulkan: the unit test
// engine/host/tests/t_android_poolslot.c checks it
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const void *v; uint64_t serial; } vkps_ent;
typedef struct { vkps_ent *e; uint32_t n; uint64_t writes, changes; } vkps;   // one table (a binding of the pool set)

// Slot id will hold view v of the image with serial: 1 = write it (another view than it holds, or nothing known), 0 = it holds that view already. *old: the view it held
// (NULL: none known); a write over a known view counts as a change (a slot rewritten under parts that may read it)
static inline int vkps_put(vkps *t, uint32_t id, const void *v, uint64_t serial, const void **old) {
    if (old) *old = NULL;
    if (!v) return 0;
    if (id >= t->n) {
        uint32_t n = t->n ? t->n : 1024; while (n <= id) n *= 2;
        vkps_ent *a = realloc(t->e, (size_t)n * sizeof *a); if (!a) return 1;
        memset(a + t->n, 0, (size_t)(n - t->n) * sizeof *a); t->e = a; t->n = n;
    }
    vkps_ent *s = &t->e[id];
    if (s->v == v && s->serial == serial) return 0;
    if (old) *old = s->v;
    if (s->v) t->changes++;
    s->v = v; s->serial = serial; t->writes++;
    return 1;
}
static inline void vkps_free(vkps *t) { free(t->e); memset(t, 0, sizeof *t); }

// The views of images that went, whose slots still name them (DM_VK_SLOT_DEAD, vka_tex_desc.c slots_dead_locked). A set of view handles: open addressing, NULL = free place
typedef struct { const void **v; uint32_t cap, n; } vkps_dead;
static inline uint32_t vkps_dead_at(const vkps_dead *d, const void *v) {   // v's place, or the free one it would take (cap a power of two, never full)
    uint32_t i = (uint32_t)(((uint64_t)(uintptr_t)v * 0x9e3779b97f4a7c15ull) >> 32) & (d->cap - 1);
    while (d->v[i] && d->v[i] != v) i = (i + 1) & (d->cap - 1);
    return i;
}
static inline int vkps_dead_has(const vkps_dead *d, const void *v) { return d->n && v && d->v[vkps_dead_at(d, v)] != NULL; }
static inline int vkps_dead_add(vkps_dead *d, const void *v) {   // 0: no memory
    if (!v) return 1;
    if (2 * (d->n + 1) > d->cap) {
        vkps_dead g = {calloc(d->cap ? 2 * (size_t)d->cap : 256, sizeof *g.v), d->cap ? 2 * d->cap : 256, d->n};
        if (!g.v) return 0;
        for (uint32_t i = 0; i < d->cap; i++) if (d->v[i]) g.v[vkps_dead_at(&g, d->v[i])] = d->v[i];
        free(d->v); *d = g;
    }
    uint32_t i = vkps_dead_at(d, v); if (!d->v[i]) { d->v[i] = v; d->n++; }
    return 1;
}
static inline void vkps_dead_clear(vkps_dead *d) { if (d->n) memset(d->v, 0, d->cap * sizeof *d->v); d->n = 0; }
// The next slot at or after id that names a view of the set; t->n = none
static inline uint32_t vkps_dead_next(const vkps *t, const vkps_dead *d, uint32_t id) { while (id < t->n && !vkps_dead_has(d, t->e[id].v)) id++; return id < t->n ? id : t->n; }
