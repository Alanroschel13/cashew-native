// Guest memory from Android's dma-buf heap on drivers that import dma-bufs and export nothing (engine/gfx/vk_android/vka_fd_alias.h: Arm's driver on Mali), against a
// made-up driver whose imported memory is the memfd it was given: which route is taken, the switch, what is closed and freed when a step fails; and the copies through
// a pipe (engine/host/plat/plat_pipe_copy.h) that read and write such memory where process_vm_readv refuses it: whole, unaligned, up to an inaccessible page, many threads
#define _GNU_SOURCE
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include "../plat/plat_pipe_copy.h"
#define FNS(X) X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkBindBufferMemory) X(vkMapMemory) X(vkUnmapMemory) \
    X(vkGetMemoryFdKHR) X(vkGetMemoryFdPropertiesKHR) X(vkGetPhysicalDeviceExternalBufferProperties)
#define DECL(f) PFN_##f f;
typedef struct { FNS(DECL) } vka_fns;
static int heap_fail;
static int fake_heap(size_t n, const char **name) { (void)name; if (heap_fail) return -1; int fd = memfd_create("heap", MFD_CLOEXEC); assert(fd >= 0 && !ftruncate(fd, (off_t)n)); return fd; }
#define VKA_HEAP_ALLOC fake_heap
#include "../../gfx/vk_android/vka_fd_alias.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int can_export, can_import, import_fail, bind_fail, broken_export, buffers, mems, owned = -1; static void *drv_map; static VkDeviceSize msize; static uint32_t got_type;
static void props(VkPhysicalDevice pd, const VkPhysicalDeviceExternalBufferInfo *i, VkExternalBufferProperties *o) {
    (void)pd; int dma = i->handleType == VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    o->externalMemoryProperties.externalMemoryFeatures = dma ? (can_import ? VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT : 0) : can_export ? VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT : 0; }
static VkResult mkbuf(VkDevice d, const VkBufferCreateInfo *i, const VkAllocationCallbacks *a, VkBuffer *o) { (void)d; (void)a; msize = i->size + 100; buffers++; *o = (VkBuffer)(uintptr_t)1; return 0; }
static void rmbuf(VkDevice d, VkBuffer b, const VkAllocationCallbacks *a) { (void)d; (void)b; (void)a; buffers--; }
static void req(VkDevice d, VkBuffer b, VkMemoryRequirements *r) { (void)d; (void)b; *r = (VkMemoryRequirements){msize, 4096, 0x7}; }
static VkResult alloc(VkDevice d, const VkMemoryAllocateInfo *i, const VkAllocationCallbacks *a, VkDeviceMemory *o) {
    (void)d; (void)a; int fd = -1;
    for (const VkBaseInStructure *s = i->pNext; s; s = s->pNext) if (s->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR) fd = ((const VkImportMemoryFdInfoKHR *)s)->fd;
    if (fd >= 0 && import_fail) return VK_ERROR_INVALID_EXTERNAL_HANDLE;
    if (fd < 0) { fd = memfd_create("driver", MFD_CLOEXEC); assert(!ftruncate(fd, (off_t)i->allocationSize)); }
    got_type = i->memoryTypeIndex; owned = fd; mems++; *o = (VkDeviceMemory)(uintptr_t)1; return 0; }
static void rmmem(VkDevice d, VkDeviceMemory m, const VkAllocationCallbacks *a) { (void)d; (void)m; (void)a; close(owned); owned = -1; mems--; }
static VkResult bindm(VkDevice d, VkBuffer b, VkDeviceMemory m, VkDeviceSize o) { (void)d; (void)b; (void)m; (void)o; return bind_fail ? VK_ERROR_OUT_OF_DEVICE_MEMORY : 0; }
static VkResult mapm(VkDevice d, VkDeviceMemory m, VkDeviceSize o, VkDeviceSize n, VkMemoryMapFlags f, void **p) { (void)d; (void)m; (void)o; (void)n; (void)f;
    drv_map = *p = mmap(NULL, msize, PROT_READ | PROT_WRITE, MAP_SHARED, owned, 0); return 0; }
static void unmapm(VkDevice d, VkDeviceMemory m) { (void)d; (void)m; assert(drv_map); munmap(drv_map, msize); drv_map = NULL; }
static VkResult getfd(VkDevice d, const VkMemoryGetFdInfoKHR *i, int *o) { (void)d; (void)i;
    if (broken_export) { *o = memfd_create("other", MFD_CLOEXEC); return ftruncate(*o, (off_t)msize) ? VK_ERROR_UNKNOWN : 0; }   // (an fd that is not the memory: the alias probe finds it)
    *o = dup(owned); return 0; }
static VkResult fdprops(VkDevice d, VkExternalMemoryHandleTypeFlagBits t, int fd, VkMemoryFdPropertiesKHR *o) { (void)d; (void)t; (void)fd; o->memoryTypeBits = 0x6; return 0; }
static int nfds(void) { DIR *d = opendir("/proc/self/fd"); int n = 0; while (readdir(d)) n++; closedir(d); return n; }

static void routes(void) {
    vka_fns f = {mkbuf, rmbuf, req, alloc, rmmem, bindm, mapm, unmapm, getfd, fdprops, props};
    VkPhysicalDeviceMemoryProperties mp = {.memoryTypeCount = 3};   // the dma-buf takes types 1 and 2; only 2 is host visible and coherent
    mp.memoryTypes[0].propertyFlags = mp.memoryTypes[2].propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    char why[240]; const int fd0 = nfds();
    const struct { const char *sw; int ex, im, broken, hfail, ifail, bfail, ok, route; } t[] = {
        {NULL, 1, 1, 0, 0, 0, 0, 1, VKA_FD_EXPORT}, {NULL, 0, 1, 0, 0, 0, 0, 1, VKA_FD_HEAP}, {NULL, 1, 1, 1, 0, 0, 0, 1, VKA_FD_HEAP}, {"1", 1, 1, 0, 0, 0, 0, 1, VKA_FD_HEAP},
        {"1", 1, 0, 0, 0, 0, 0, 1, VKA_FD_EXPORT}, {"0", 0, 1, 0, 0, 0, 0, 0, VKA_FD_UNSET}, {NULL, 0, 0, 0, 0, 0, 0, 0, VKA_FD_UNSET}, {NULL, 0, 1, 0, 1, 0, 0, 0, VKA_FD_UNSET},
        {NULL, 0, 1, 0, 0, 1, 0, 0, VKA_FD_UNSET}, {NULL, 0, 1, 0, 0, 0, 1, 0, VKA_FD_UNSET}};
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) {
        if (t[i].sw) setenv("DM_VK_DMAHEAP", t[i].sw, 1); else unsetenv("DM_VK_DMAHEAP");
        can_export = t[i].ex; can_import = t[i].im; broken_export = t[i].broken; heap_fail = t[i].hfail; import_fail = t[i].ifail; bind_fail = t[i].bfail;
        int ok = vka_fd_probe(&f, NULL, NULL, &mp, 1, why, sizeof why);
        CHECK(ok == t[i].ok && vka_fd_route == t[i].route, "case %zu: ok %d route %d (%s)", i, ok, vka_fd_route, why);
        CHECK(!buffers && !mems && !drv_map && nfds() == fd0, "case %zu: left behind: %d buffers, %d memories, %d fds", i, buffers, mems, nfds() - fd0);
        CHECK(why[0], "case %zu: says why", i);
        if (ok && t[i].route == VKA_FD_HEAP) CHECK(got_type == 2, "case %zu: the host visible type both accept, got %u", i, got_type);
    }
    // The guest range keeps the memory after the copy's own map and the fd go, as place() leaves it
    unsetenv("DM_VK_DMAHEAP"); can_export = 0; can_import = 1; broken_export = heap_fail = import_fail = bind_fail = 0;
    CHECK(vka_fd_probe(&f, NULL, NULL, &mp, 1, why, sizeof why), "heap route");
    vka_fd_memory m; const size_t n = 5 * 4096; CHECK(!vka_fd_create(&f, NULL, NULL, &mp, n, 1, &m) && m.own > n && m.fd >= 0, "a pool's memory");
    strcpy(m.mapped, "pool"); char *g = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_SHARED, m.fd, 0); close(m.fd); m.fd = -1; vka_fd_unmap(&f, NULL, &m);
    CHECK(!strcmp(g, "pool") && !m.mapped && !m.own, "the guest's map holds the bytes"); munmap(g, n); vka_fd_destroy(&f, NULL, &m);
    CHECK(!buffers && !mems && nfds() == fd0, "all given back");
}

static void *worker(void *a) {
    unsigned s = (unsigned)(uintptr_t)a; uint8_t *x = malloc(300000), *y = malloc(300000); long bad = 0;
    for (int i = 0; i < 60; i++) { size_t n = 1 + (size_t)rand_r(&s) % 299999; for (size_t k = 0; k < n; k++) x[k] = (uint8_t)(k * 7 + s); bad += plat_pipe_copy(y, x, n) != n || memcmp(x, y, n); }
    free(x); free(y); return (void *)bad;
}
static void pipes(void) {
    const size_t pg = 4096, n = 64 * pg; uint8_t *a = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0), *b = malloc(n);
    for (size_t i = 0; i < n; i++) a[i] = (uint8_t)(i * 31 >> 3);
    CHECK(plat_pipe_copy(b, a, n) == n && !memcmp(a, b, n), "whole"); CHECK(plat_pipe_copy(b, a + 13, n - 13) == n - 13 && !memcmp(a + 13, b, n - 13), "unaligned"); CHECK(!plat_pipe_copy(b, a, 0), "nothing");
    mprotect(a + 40 * pg, pg, PROT_NONE);
    size_t k = plat_pipe_copy(b, a + 100, n - 100); CHECK(k == 40 * pg - 100 && !memcmp(a + 100, b, k), "up to the inaccessible page: %zu", k);
    CHECK(!plat_pipe_copy(b, a + 40 * pg, 16), "inaccessible source"); 
    CHECK(plat_pipe_copy(a + 39 * pg, b, 2 * pg) <= pg, "a destination that stops"); CHECK(!plat_pipe_copy(a + 40 * pg, b, 16), "inaccessible destination");
    memset(b, 0x5a, n); CHECK(plat_pipe_copy(a, b, 8 * pg) == 8 * pg && !memcmp(a, b, 8 * pg), "nothing of a failed copy comes out of the next one");
    pthread_t th[12]; for (uintptr_t i = 0; i < 12; i++) pthread_create(&th[i], NULL, worker, (void *)(i + 1));
    for (int i = 0; i < 12; i++) { void *r; pthread_join(th[i], &r); CHECK(!r, "thread %d: %ld copies wrong", i, (long)r); }
    munmap(a, n); free(b);
}
int main(void) { routes(); pipes(); printf("%s\n", fails ? "FAILED" : "fdheap: routes, cleanup and pipe copies OK"); return fails != 0; }
