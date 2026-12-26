// Command memory kept in the host's ordinary memory (DM_NVN_CMD_SHADOW; nvn_cmdmem.c nvnCommandBufferAddCommandMemory)
// The host's command records lie in the game's command memory, inside a memory pool. A pool the GPU was given an address in is placed as Vulkan memory, and with Arm's driver that
// is a dma-buf from Android's "system-uncached" heap (vka_fd_alias.h): the replay then reads every record's header and payload with uncached loads. Each pool the game records into
// gets a shadow here, an anonymous mapping of the pool's size, and a grant at offset o of the pool is recorded at offset o of the shadow. So the record memory lives exactly as
// long as the game thinks its command memory does: the game gives the bytes out again when they are dead, and gets the same shadow bytes for them. Nothing but records is ever read
// from command memory, and the game sees none of it (a handle is opaque). A shadow is never unmapped: a replay a frame behind may still read it after the pool is finalized; a new
// pool inside its range takes it over. Pages are the kernel's to give at the first write; CMDSHADOW_MAX bounds how much is touched, after which a grant stays in the pool.
// Free of NVN; the caller holds a lock. Tested by engine/host/tests/t_nvn_cmdshadow.c
#ifndef NVN_CMDSHADOW_H
#define NVN_CMDSHADOW_H
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>

#define CMDSHADOW_N 32
#define CMDSHADOW_BLOCK ((size_t)64 << 10)
#define CMDSHADOW_MAX ((size_t)96 << 20)
typedef struct { uintptr_t base; size_t size; uint8_t *mem; uint8_t *used; } nvn_cmdshadow_ent;   // used: one bit a block granted so far
typedef struct { nvn_cmdshadow_ent e[CMDSHADOW_N]; int n; size_t touched; } nvn_cmdshadow;

// The shadow's bytes for [a, a + n) in the pool [base, base + size), or NULL: the grant stays where the game put it
static inline uint8_t *nvn_cmdshadow_at(nvn_cmdshadow *s, uintptr_t base, size_t size, uintptr_t a, size_t n) {
    if (!n || a < base || n > size || a - base > size - n) return NULL;
    nvn_cmdshadow_ent *e = NULL;
    for (int i = s->n - 1; i >= 0 && !e; i--) if (a >= s->e[i].base && n <= s->e[i].size && a - s->e[i].base <= s->e[i].size - n) e = &s->e[i];
    if (!e) {
        if (s->n == CMDSHADOW_N) return NULL;
        size_t blocks = (size + CMDSHADOW_BLOCK - 1) / CMDSHADOW_BLOCK;
        uint8_t *u = calloc((blocks + 7) / 8, 1); if (!u) return NULL;
        // the pool's own place in a page, so a record is aligned as it was
        size_t pad = base & 0xffff; void *m = mmap(NULL, size + pad, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (m == MAP_FAILED) { free(u); return NULL; }
        e = &s->e[s->n++]; *e = (nvn_cmdshadow_ent){base, size, (uint8_t *)m + pad, u};
    }
    size_t o = a - e->base, b0 = o / CMDSHADOW_BLOCK, b1 = (o + n - 1) / CMDSHADOW_BLOCK, fresh = 0;
    for (size_t b = b0; b <= b1; b++) fresh += !(e->used[b / 8] >> (b % 8) & 1);
    if (s->touched + fresh * CMDSHADOW_BLOCK > CMDSHADOW_MAX) return NULL;
    for (size_t b = b0; b <= b1; b++) e->used[b / 8] |= (uint8_t)(1u << (b % 8));
    s->touched += fresh * CMDSHADOW_BLOCK;
    return e->mem + o;
}
// The k-th shadow's bytes for guest [lo, hi), for the host-lent segments that hang off records there (hostseg_release): 1 and the range, or 0 when it has none of them
static inline int nvn_cmdshadow_range(const nvn_cmdshadow *s, int k, uintptr_t lo, uintptr_t hi, uintptr_t *slo, uintptr_t *shi) {
    const nvn_cmdshadow_ent *e = &s->e[k]; uintptr_t a = lo > e->base ? lo : e->base, b = hi < e->base + e->size ? hi : e->base + e->size;
    if (a >= b) return 0;
    *slo = (uintptr_t)e->mem + (a - e->base); *shi = (uintptr_t)e->mem + (b - e->base); return 1;
}
#endif
