// Optional implementation-dependent CPU alias of exported Vulkan memory. OPAQUE_FD does not promise mmap support: never use this path until the actual device's
// export and bidirectional alias probe passes. The driver's original map stays alive; replacing the guest alias never moves the driver's own mapping.
//
// Second route, the other way round: a dma-buf from Android's heap (/dev/dma_heap/system-uncached, else /dev/dma_heap/system) imported into the driver and mapped at the
// guest address. For drivers that import dma-bufs but export no buffer memory: Arm's own driver on Mali (Mali-G615 of the Dimensity 8300 / 8350, driver r44p1; also seen on the
// Mali-G720 and G57). Ported from the X6 engine's nr_pool_fd.c, where every game's pools run this way on the POCO X6 Pro. The uncached heap is asked first: the GPU and
// the CPU see each other's writes with no cache upkeep.
// DM_VK_DMAHEAP: unset = the export first and the heap where it does not pass, 1 = the heap first, 0 = never the heap. DM_VK_FD_ALIAS=0: neither
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static VkBufferUsageFlags vka_guest_usage(int bda) {
    return VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
           VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT |
           VK_BUFFER_USAGE_UNIFORM_TEXEL_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_TEXEL_BUFFER_BIT | (bda ? VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT : 0);
}

enum { VKA_FD_UNSET, VKA_FD_EXPORT, VKA_FD_HEAP };
__attribute__((weak)) int vka_fd_route;   // the route whose probe passed (weak: one variable for the files that include this header)

// own: the bytes at mapped are this file's own mmap of the fd (the heap route), not the driver's vkMapMemory
typedef struct { VkBuffer buf; VkDeviceMemory mem; void *mapped; int fd; size_t own; } vka_fd_memory;

static void vka_fd_unmap(vka_fns *f, VkDevice dev, vka_fd_memory *m) {
    if (m->mapped) { if (m->own) munmap(m->mapped, m->own); else f->vkUnmapMemory(dev, m->mem); }
    m->mapped = NULL; m->own = 0;
}

static void vka_fd_destroy(vka_fns *f, VkDevice dev, vka_fd_memory *m) {
    if (m->fd >= 0) close(m->fd);
    vka_fd_unmap(f, dev, m);
    if (m->buf) f->vkDestroyBuffer(dev, m->buf, NULL);
    if (m->mem) f->vkFreeMemory(dev, m->mem, NULL);
    *m = (vka_fd_memory){.fd = -1};
}

static VkResult vka_fd_export(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp,
                              VkDeviceSize n, int bda, vka_fd_memory *out) {
    *out = (vka_fd_memory){.fd = -1};
    if (!f->vkGetMemoryFdKHR || !f->vkGetPhysicalDeviceExternalBufferProperties) return VK_ERROR_EXTENSION_NOT_PRESENT;
    VkPhysicalDeviceExternalBufferInfo qi = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_BUFFER_INFO, .usage = vka_guest_usage(bda),
                                            .handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT};
    VkExternalBufferProperties ep = {VK_STRUCTURE_TYPE_EXTERNAL_BUFFER_PROPERTIES}; f->vkGetPhysicalDeviceExternalBufferProperties(pd, &qi, &ep);
    if (!(ep.externalMemoryProperties.externalMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT)) return VK_ERROR_FEATURE_NOT_PRESENT;
    VkExternalMemoryBufferCreateInfo ei = {VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO, .handleTypes = qi.handleType};
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &ei, .size = n, .usage = qi.usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkResult r = f->vkCreateBuffer(dev, &bi, NULL, &out->buf); if (r) return r;
    VkMemoryRequirements mr; f->vkGetBufferMemoryRequirements(dev, out->buf, &mr);
    uint32_t type = UINT32_MAX; const VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++) if ((mr.memoryTypeBits & (1u << i)) && (mp->memoryTypes[i].propertyFlags & hv) == hv) {
        if (type == UINT32_MAX || (mp->memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT)) type = i;
    }
    if (type == UINT32_MAX) { r = VK_ERROR_FEATURE_NOT_PRESENT; goto fail; }
    VkMemoryAllocateFlagsInfo af = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryDedicatedAllocateInfo ded = {VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = bda ? &af : NULL, .buffer = out->buf};
    VkExportMemoryAllocateInfo ex = {VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, .pNext = &ded, .handleTypes = qi.handleType};
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &ex, .allocationSize = mr.size, .memoryTypeIndex = type};
    if ((r = f->vkAllocateMemory(dev, &ai, NULL, &out->mem)) || (r = f->vkBindBufferMemory(dev, out->buf, out->mem, 0)) ||
        (r = f->vkMapMemory(dev, out->mem, 0, VK_WHOLE_SIZE, 0, &out->mapped))) goto fail;
    VkMemoryGetFdInfoKHR gi = {VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR, .memory = out->mem, .handleType = qi.handleType};
    if ((r = f->vkGetMemoryFdKHR(dev, &gi, &out->fd))) goto fail;
    return VK_SUCCESS;
fail:
    vka_fd_destroy(f, dev, out); return r;
}

// Android's dma-buf heaps (linux/dma-heap.h, which not every NDK has). The heap stays open for the process
struct vka_heap_alloc { uint64_t len; uint32_t fd, fd_flags; uint64_t heap_flags; };
#ifndef VKA_HEAP_ALLOC   // (the test replaces both)
#define VKA_HEAP_IOCTL _IOWR('H', 0x0, struct vka_heap_alloc)
static const char *vka_heap_name(int i) { static const char *const k[] = {"/dev/dma_heap/system-uncached", "/dev/dma_heap/system"}; return i >= 0 && i < 2 ? k[i] : NULL; }
static int vka_heap_alloc(size_t n, const char **name) {   // an fd of n bytes, or -1 (errno)
    static int hfd = -1, which;   // (callers: the device's creation, then place / join under g_pl)
    for (int i = 0; hfd < 0 && vka_heap_name(i); i++) if ((hfd = open(vka_heap_name(i), O_RDONLY | O_CLOEXEC)) >= 0) which = i;
    if (hfd < 0) return -1;
    if (name) *name = vka_heap_name(which);
    struct vka_heap_alloc a = {.len = n, .fd_flags = O_RDWR | O_CLOEXEC};
    return ioctl(hfd, VKA_HEAP_IOCTL, &a) < 0 ? -1 : (int)a.fd;
}
#define VKA_HEAP_ALLOC vka_heap_alloc
#endif

static VkResult vka_fd_heap(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp,
                            VkDeviceSize n, int bda, vka_fd_memory *out) {
    *out = (vka_fd_memory){.fd = -1};
    if (!f->vkGetMemoryFdPropertiesKHR || !f->vkGetPhysicalDeviceExternalBufferProperties) return VK_ERROR_EXTENSION_NOT_PRESENT;
    const VkExternalMemoryHandleTypeFlagBits ht = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    VkPhysicalDeviceExternalBufferInfo qi = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_BUFFER_INFO, .usage = vka_guest_usage(bda), .handleType = ht};
    VkExternalBufferProperties ep = {VK_STRUCTURE_TYPE_EXTERNAL_BUFFER_PROPERTIES}; f->vkGetPhysicalDeviceExternalBufferProperties(pd, &qi, &ep);
    if (!(ep.externalMemoryProperties.externalMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT)) return VK_ERROR_FEATURE_NOT_PRESENT;
    VkExternalMemoryBufferCreateInfo ei = {VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO, .handleTypes = ht};
    VkBufferCreateInfo bi = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = &ei, .size = n, .usage = qi.usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VkResult r = f->vkCreateBuffer(dev, &bi, NULL, &out->buf); if (r) return r;
    VkMemoryRequirements mr; f->vkGetBufferMemoryRequirements(dev, out->buf, &mr);
    const size_t pg = (size_t)getpagesize(), hn = ((size_t)(mr.size > n ? mr.size : n) + pg - 1) & ~(pg - 1);
    if ((out->fd = VKA_HEAP_ALLOC(hn, NULL)) < 0) { r = VK_ERROR_OUT_OF_HOST_MEMORY; goto fail; }
    VkMemoryFdPropertiesKHR fp = {VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
    if ((r = f->vkGetMemoryFdPropertiesKHR(dev, ht, out->fd, &fp))) goto fail;
    uint32_t type = UINT32_MAX, bits = mr.memoryTypeBits & fp.memoryTypeBits; const VkMemoryPropertyFlags hv = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (uint32_t i = 0; i < mp->memoryTypeCount; i++) if (bits & (1u << i)) {   // (the CPU maps the fd itself: a type that is not host visible works too, last)
        if (type == UINT32_MAX || ((mp->memoryTypes[i].propertyFlags & hv) == hv && (mp->memoryTypes[type].propertyFlags & hv) != hv)) type = i;
    }
    if (type == UINT32_MAX) { r = VK_ERROR_FEATURE_NOT_PRESENT; goto fail; }
    int vfd = dup(out->fd); if (vfd < 0) { r = VK_ERROR_TOO_MANY_OBJECTS; goto fail; }   // (the driver owns vfd after a successful import)
    VkMemoryAllocateFlagsInfo af = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryDedicatedAllocateInfo ded = {VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO, .pNext = bda ? &af : NULL, .buffer = out->buf};
    VkImportMemoryFdInfoKHR im = {VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR, .pNext = &ded, .handleType = ht, .fd = vfd};
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .pNext = &im, .allocationSize = hn, .memoryTypeIndex = type};
    if ((r = f->vkAllocateMemory(dev, &ai, NULL, &out->mem))) { close(vfd); out->mem = VK_NULL_HANDLE; goto fail; }
    if ((r = f->vkBindBufferMemory(dev, out->buf, out->mem, 0))) goto fail;
    void *p = mmap(NULL, hn, PROT_READ | PROT_WRITE, MAP_SHARED, out->fd, 0);
    if (p == MAP_FAILED) { r = VK_ERROR_MEMORY_MAP_FAILED; goto fail; }
    out->mapped = p; out->own = hn;
    return VK_SUCCESS;
fail:
    vka_fd_destroy(f, dev, out); return r;
}

static VkResult vka_fd_create(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp,
                              VkDeviceSize n, int bda, vka_fd_memory *out) {
    return (vka_fd_route == VKA_FD_HEAP ? vka_fd_heap : vka_fd_export)(f, pd, dev, mp, n, bda, out);
}

static int vka_fd_enabled(void) { const char *e = getenv("DM_VK_FD_ALIAS"); return !e || strcmp(e, "0"); }

static int vka_fd_probe_route(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp, int bda, char *why, size_t whyn) {
    const size_t n = 65536; vka_fd_memory m; VkResult r = vka_fd_create(f, pd, dev, mp, n, bda, &m);
    if (r) { snprintf(why, whyn, "%s failed (%d)", vka_fd_route == VKA_FD_HEAP ? "dma-buf heap import" : "export allocation", r); return 0; }
    void *at = mmap(NULL, n, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); int ok = 0;
    if (at != MAP_FAILED) {
        void *a = mmap(at, n, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, m.fd, 0);
        if (a != MAP_FAILED) {
            volatile uint32_t *original = m.mapped, *alias = a; ok = 1;
            for (size_t i = 0; i < n / 4; i++) original[i] = (uint32_t)i ^ 0x5eed1234;
            for (size_t i = 0; i < n / 4; i++) if (alias[i] != ((uint32_t)i ^ 0x5eed1234)) { ok = 0; break; }
            for (size_t i = 0; i < n / 4; i++) alias[i] = (uint32_t)i ^ 0xc0ffee00;
            if (mprotect((char *)a + 4096, 4096, PROT_READ) || mprotect((char *)a + 4096, 4096, PROT_READ | PROT_WRITE)) ok = 0;
            for (size_t i = 0; i < n / 4; i++) if (original[i] != ((uint32_t)i ^ 0xc0ffee00) || alias[i] != original[i]) { ok = 0; break; }
            snprintf(why, whyn, "%s bidirectional fixed alias and mprotect%s", ok ? "passed" : "failed", vka_fd_route == VKA_FD_HEAP ? " (dma-buf heap imported)" : "");
        } else snprintf(why, whyn, "exported fd mmap failed (errno %d)", errno);
        munmap(at, n);
    } else snprintf(why, whyn, "alias reservation failed (errno %d)", errno);
    vka_fd_destroy(f, dev, &m); return ok;
}

// The routes in the order DM_VK_DMAHEAP asks; the first that passes stays the route of the run (vka_fd_route). why: each route's result
static int vka_fd_probe(vka_fns *f, VkPhysicalDevice pd, VkDevice dev, const VkPhysicalDeviceMemoryProperties *mp, int bda, char *why, size_t whyn) {
    const char *e = getenv("DM_VK_DMAHEAP"); const int first = e && !strcmp(e, "1"), never = e && !strcmp(e, "0"); size_t k = 0;
    const int order[2] = {first ? VKA_FD_HEAP : VKA_FD_EXPORT, first ? VKA_FD_EXPORT : VKA_FD_HEAP};
    if (whyn) why[0] = 0;
    for (int i = 0; i < 2; i++) {
        if (order[i] == VKA_FD_HEAP && never) continue;
        char w[96] = ""; vka_fd_route = order[i];
        const int ok = vka_fd_probe_route(f, pd, dev, mp, bda, w, sizeof w);
        if (k < whyn) k += (size_t)snprintf(why + k, whyn - k, "%s%s", k ? "; " : "", w);
        if (ok) return 1;
    }
    vka_fd_route = VKA_FD_UNSET; return 0;
}
