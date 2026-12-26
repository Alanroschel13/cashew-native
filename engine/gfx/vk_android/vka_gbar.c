// The game's barriers between compute dispatches (Android): recorded as the narrowest Vulkan barrier that keeps NVN's ordering (the choice: vka_gbar.h).
// A game whose compute dispatches are many and small (Pokémon Pokopia's GPU particle emitters: up to 1,500 1-group dispatches a frame, each followed by the game's barrier)
// paid a full ALL_COMMANDS barrier for each, about 8 us of Adreno GPU time apiece (peanuts-docs/reference/rendering.md "A full barrier between the game's compute dispatches").
// A game barrier taken outside a draw pass (vka_exec.c OP_BARRIER) is left pending here when nothing but dispatches and state was recorded since the last full barrier; the
// command recorded next into the replay's command buffer decides what it becomes. To see every command, the vk table's work commands go through here (vka_gbar_install,
// on top of the command encoder's entries): copies, fills, updates, clears, blits, resolves, a pass's begin, dispatches and pipeline barriers. State commands, and the draws
// and clears inside a pass (a pass begins with a work command, which settles anything pending), are not wrapped. Commands into any other command buffer, or from any other
// thread, pass straight through.
// DM_VK_BAR_NARROW=0 (live) records every game barrier as a full barrier at once, as before.
#include "vka.h"
#include "vka_gbar.h"
#include <stdio.h>

_Static_assert(VKGB_STAGE_COMPUTE == VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT && VKGB_STAGE_ALL == VK_PIPELINE_STAGE_ALL_COMMANDS_BIT && VKGB_ACC_SHADER_WRITE == VK_ACCESS_SHADER_WRITE_BIT
               && VKGB_ACC_MEM_READ == VK_ACCESS_MEMORY_READ_BIT && VKGB_ACC_MEM_WRITE == VK_ACCESS_MEMORY_WRITE_BIT, "vkgb_host_bar's bits");
static _Atomic(VkCommandBuffer) g_tcb;   // the replay's command buffer being recorded (vka_gbar_cb); the state below is the replay thread's
static vkgb G; static vkgb_stats GS, GS0;

#define GB_FNS(X) X(vkCmdPipelineBarrier) X(vkCmdCopyBuffer) X(vkCmdUpdateBuffer) X(vkCmdFillBuffer) X(vkCmdCopyBufferToImage) X(vkCmdCopyImageToBuffer) \
    X(vkCmdCopyImage) X(vkCmdBlitImage) X(vkCmdResolveImage) X(vkCmdClearColorImage) X(vkCmdClearDepthStencilImage) X(vkCmdBeginRendering) X(vkCmdBeginRenderPass) \
    X(vkCmdDispatch) X(vkCmdDispatchIndirect) X(vkCmdDispatchBase)
#define GB_DECL(f) PFN_##f f;
static struct { GB_FNS(GB_DECL) } N;   // the next layer (the encoder's entries, or the driver's)

// The barrier at a draw pass's end (vka_gbar.h vkpb): PB what is due, the images drawn since the last whole barrier (fresh; more than FRESH_MAX: any image counts)
enum { FRESH_MAX = 64 };
static vkpb PB; static struct { const vka_img *im; VkDeviceMemory fam; } g_fresh[FRESH_MAX]; static int g_nfresh, g_fresh_over;   // fam: the memory an image family shares (none: null)
static uint64_t g_pb_narrow, g_pb_whole, g_pb_vread;
static uint64_t g_all_n;   // barriers in the replay's command buffer that hold every later stage back (the overlay's Barriers row)
uint64_t vka_gbar_whole_count(void) { return g_all_n + g_pb_whole; }
static const vka_img *canon(const vka_img *im) { while (im && im->par) im = im->par; return im; }
static void pb_rec(VkCommandBuffer cb, int b, uint32_t src, uint32_t acc) {
    if (b == VKPB_NOTHING) return;
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = acc, .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    VkPipelineStageFlags dst = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    if (b == VKPB_NARROW) {
        dst = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_INPUT_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                           VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        g_pb_narrow++;
    } else { g_pb_whole++; g_nfresh = g_fresh_over = 0; }
    N.vkCmdPipelineBarrier(cb, src, dst, 0, 1, &mb, 0, NULL, 0, NULL);
}
static inline void pb_work(VkCommandBuffer cb, int full) {
    uint32_t s, a; int b = vkpb_work(&PB, full, &s, &a);
    if (full) g_nfresh = g_fresh_over = 0;
    pb_rec(cb, b, s, a);
}
// vka_rp_end: 1 = left due here, 0 = the caller records the barrier to every stage now, from *src / *acc (which then cover the passes before it too)
int vka_gbar_pass_end(VkCommandBuffer cb, VkPipelineStageFlags *src, VkAccessFlags *acc, int writes, vka_img *const *im, int n) {
    int on = cb && cb == atomic_load_explicit(&g_tcb, memory_order_relaxed) && vka_bar_scoped() && VKA_ENV("DM_VK_BAR_PASS", V.driver_id == VK_DRIVER_ID_ARM_PROPRIETARY);
    uint32_t s = *src, a = *acc; int b = vkpb_end(&PB, on, writes, &s, &a);
    *src = s; *acc = a;
    if (b == VKPB_WHOLE) { g_nfresh = g_fresh_over = 0; return 0; }
    for (int i = 0; i < n; i++) {
        const vka_img *x = canon(im[i]); int k = 0; if (!x) continue;
        while (k < g_nfresh && g_fresh[k].im != x) k++;
        if (k < g_nfresh) continue;
        if (g_nfresh < FRESH_MAX) { g_fresh[g_nfresh].im = x; g_fresh[g_nfresh++].fam = x->m.fam ? x->m.dm : VK_NULL_HANDLE; } else g_fresh_over = 1;
    }
    G.since = VKGB_NONE;   // as after the barrier it stands for (g_vkCmdPipelineBarrier): a game barrier right after the pass adds nothing
    return 1;
}
int vka_gbar_fresh_any(void) { return g_nfresh != 0; }
int vka_gbar_fresh(const vka_img *im) {   // the image was drawn into since the last whole barrier
    if (!im || !g_nfresh) return 0;
    if (g_fresh_over) return 1;
    im = canon(im); for (int k = 0; k < g_nfresh; k++) if (g_fresh[k].im == im || (im->m.fam && g_fresh[k].fam == im->m.dm)) return 1;
    return 0;
}
// Right before a pass of the game's draws begins (vka_draw.c rp_begin): 1 = it began behind a narrow barrier only
int vka_gbar_pass_begin(VkCommandBuffer cb) {
    if (!cb || cb != atomic_load_explicit(&g_tcb, memory_order_relaxed)) return 0;
    uint32_t s, a; int b = vkpb_begin(&PB, 0, &s, &a);
    pb_rec(cb, b, s, a); return b == VKPB_NARROW;
}
// A draw reads a fresh image before the fragment stage, no pass open: what is due goes to every stage
void vka_gbar_pass_whole(VkCommandBuffer cb) {
    if (!cb || cb != atomic_load_explicit(&g_tcb, memory_order_relaxed)) return;
    uint32_t s, a; int b = vkpb_begin(&PB, 1, &s, &a);
    if (b) g_pb_vread++;
    pb_rec(cb, b, s, a);
}
void vka_gbar_pass_stats(char *b, size_t n, double frames) {
    static uint64_t n0, w0, v0;
    if (n) b[0] = 0;
    if (frames > 0 && g_pb_narrow + g_pb_whole != n0 + w0)
        snprintf(b, n, "pass ends per frame: %.1f to the next pass's fragment side only, %.1f to every stage, %.1f of those for a vertex stage sampling a drawn image (DM_VK_BAR_PASS)",
                 (g_pb_narrow - n0) / frames, (g_pb_whole - w0) / frames, (g_pb_vread - v0) / frames);
    n0 = g_pb_narrow; w0 = g_pb_whole; v0 = g_pb_vread;
}

static void rec(VkCommandBuffer cb, int b, int ind) {
    VkPipelineStageFlags src = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, dst;
    VkMemoryBarrier mb = {VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT};
    if (b == VKGB_B_NARROW) {   // compute writes to the next dispatches' reads and writes (and their indirect group counts)
        dst = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | (ind ? VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT : 0);
        mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_UNIFORM_READ_BIT | (ind ? VK_ACCESS_INDIRECT_COMMAND_READ_BIT : 0);
    } else if (b == VKGB_B_INDIRECT) { dst = VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT; mb.dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT; }
    else { dst = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT; mb.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT; }   // VKGB_B_SETTLE
    N.vkCmdPipelineBarrier(cb, src, dst, 0, 1, &mb, 0, NULL, 0, NULL);
}
static inline void pre(VkCommandBuffer cb, int kind) {
    if (!cb || cb != atomic_load_explicit(&g_tcb, memory_order_relaxed)) return;
    if (PB.due && kind != VKGB_C_STATE) pb_work(cb, 0);   // a pass's end left due (DM_VK_BAR_PASS)
    int ind, b = vkgb_cmd(&G, kind, &ind, &GS);
    if (b) rec(cb, b, ind);
}
#define W(f, kind, params, ...) static void VKAPI_CALL g_##f params { pre(cb, kind); N.f(cb, __VA_ARGS__); }
W(vkCmdCopyBuffer, VKGB_C_WORK, (VkCommandBuffer cb, VkBuffer s, VkBuffer d, uint32_t n, const VkBufferCopy *r), s, d, n, r)
W(vkCmdUpdateBuffer, VKGB_C_WORK, (VkCommandBuffer cb, VkBuffer d, VkDeviceSize o, VkDeviceSize n, const void *p), d, o, n, p)
W(vkCmdFillBuffer, VKGB_C_WORK, (VkCommandBuffer cb, VkBuffer d, VkDeviceSize o, VkDeviceSize n, uint32_t v), d, o, n, v)
W(vkCmdCopyBufferToImage, VKGB_C_WORK, (VkCommandBuffer cb, VkBuffer b, VkImage im, VkImageLayout l, uint32_t n, const VkBufferImageCopy *r), b, im, l, n, r)
W(vkCmdCopyImageToBuffer, VKGB_C_WORK, (VkCommandBuffer cb, VkImage im, VkImageLayout l, VkBuffer b, uint32_t n, const VkBufferImageCopy *r), im, l, b, n, r)
W(vkCmdCopyImage, VKGB_C_WORK, (VkCommandBuffer cb, VkImage s, VkImageLayout sl, VkImage d, VkImageLayout dl, uint32_t n, const VkImageCopy *r), s, sl, d, dl, n, r)
W(vkCmdBlitImage, VKGB_C_WORK, (VkCommandBuffer cb, VkImage s, VkImageLayout sl, VkImage d, VkImageLayout dl, uint32_t n, const VkImageBlit *r, VkFilter f), s, sl, d, dl, n, r, f)
W(vkCmdResolveImage, VKGB_C_WORK, (VkCommandBuffer cb, VkImage s, VkImageLayout sl, VkImage d, VkImageLayout dl, uint32_t n, const VkImageResolve *r), s, sl, d, dl, n, r)
W(vkCmdClearColorImage, VKGB_C_WORK, (VkCommandBuffer cb, VkImage im, VkImageLayout l, const VkClearColorValue *v, uint32_t n, const VkImageSubresourceRange *r), im, l, v, n, r)
W(vkCmdClearDepthStencilImage, VKGB_C_WORK, (VkCommandBuffer cb, VkImage im, VkImageLayout l, const VkClearDepthStencilValue *v, uint32_t n, const VkImageSubresourceRange *r), im, l, v, n, r)
W(vkCmdBeginRendering, VKGB_C_WORK, (VkCommandBuffer cb, const VkRenderingInfo *ri), ri)
W(vkCmdBeginRenderPass, VKGB_C_WORK, (VkCommandBuffer cb, const VkRenderPassBeginInfo *rb, VkSubpassContents sc), rb, sc)
W(vkCmdDispatch, VKGB_C_DISPATCH, (VkCommandBuffer cb, uint32_t x, uint32_t y, uint32_t z), x, y, z)
W(vkCmdDispatchIndirect, VKGB_C_DISPATCH_IND, (VkCommandBuffer cb, VkBuffer b, VkDeviceSize o), b, o)
W(vkCmdDispatchBase, VKGB_C_DISPATCH, (VkCommandBuffer cb, uint32_t bx, uint32_t by, uint32_t bz, uint32_t x, uint32_t y, uint32_t z), bx, by, bz, x, y, z)
// A full barrier (vka_barrier_at: every stage, every write to every read) covers anything pending; any other barrier (an image's layout change, the submission's end
// toward the host) is work of its own: what is pending is recorded before it
static void VKAPI_CALL g_vkCmdPipelineBarrier(VkCommandBuffer cb, VkPipelineStageFlags s, VkPipelineStageFlags d, VkDependencyFlags f, uint32_t nm, const VkMemoryBarrier *m,
                                              uint32_t nb, const VkBufferMemoryBarrier *b, uint32_t ni, const VkImageMemoryBarrier *i) {
    // treat COMPUTE->ALL as VKGB_C_FULL (avoids duplicate settle) and reset since=VKGB_NONE after non-compute scoped barriers to ALL_COMMANDS
    // (vkgb_host_bar); DM_VK_BAR_SCOPED=0 (live) keeps the rule from before them
    int full = 0, dst_all = 0, scoped = vka_bar_scoped();
    for (uint32_t k = 0; k < nm && !full; k++) {
        int h = vkgb_host_bar(s, d, m[k].srcAccessMask, m[k].dstAccessMask, nb || ni, scoped);
        if (h == VKGB_H_FULL) full = 1; else if (h == VKGB_H_SINCE_NONE) dst_all = 1;
    }
    // from every stage and write to every stage: covers a pass's end left due (a compute-to-everything one, full above, does not)
    if (cb && cb == atomic_load_explicit(&g_tcb, memory_order_relaxed) && s == VK_PIPELINE_STAGE_ALL_COMMANDS_BIT && d == VK_PIPELINE_STAGE_ALL_COMMANDS_BIT)
        for (uint32_t k = 0; k < nm; k++) if ((m[k].srcAccessMask & VK_ACCESS_MEMORY_WRITE_BIT) && (m[k].dstAccessMask & (VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT)) == (VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT)) { pb_work(cb, 1); break; }
    pre(cb, full ? VKGB_C_FULL : VKGB_C_WORK);
    if (d == VK_PIPELINE_STAGE_ALL_COMMANDS_BIT && cb && cb == atomic_load_explicit(&g_tcb, memory_order_relaxed)) g_all_n++;
    N.vkCmdPipelineBarrier(cb, s, d, f, nm, m, nb, b, ni, i);
    if (dst_all && cb && cb == atomic_load_explicit(&g_tcb, memory_order_relaxed)) G.since = VKGB_NONE;

}
#define GB_HOOK(f) N.f = vk.f; if (N.f) vk.f = g_##f;
void vka_gbar_install(void) {   // vka_dev.c, after vka_enc_install
    static int done; if (done) return; done = 1;
    GB_FNS(GB_HOOK)
}
// The replay's command buffer: a submission's first, or the next part's (vka_exec.c). What came before it is not known until its first full barrier
void vka_gbar_cb(VkCommandBuffer cb) { vkgb_reset(&G); vkpb_reset(&PB); g_nfresh = g_fresh_over = 0; atomic_store_explicit(&g_tcb, cb, memory_order_relaxed); }
// Before the command buffer ends (a part of the submission goes to the queue): what is pending or owed, recorded (a barrier in one part covers the parts after it)
void vka_gbar_settle(VkCommandBuffer cb) { pre(cb, VKGB_C_WORK); }
// A game barrier outside a draw pass (vka_exec.c OP_BARRIER): 1 = taken, 0 = the caller records the full barrier
int vka_gbar_game(VkCommandBuffer cb, uint32_t bits) {
    if (!cb || cb != atomic_load_explicit(&g_tcb, memory_order_relaxed) || vka_rp_is_open()) { GS.full++; return 0; }
    if (!vkgb_game(&G, bits, VKA_ENV("DM_VK_BAR_NARROW", 1) != 0, &GS)) return 0;
    // The dispatches before it need no barrier of the host's after them ("Dispatch order"): this one is recorded before any other work
    { extern uint64_t vka_disp_cleared; VkCommandBuffer p = cb; if (atomic_compare_exchange_strong(&vka_disp_pend, &p, VK_NULL_HANDLE)) vka_disp_cleared++; }
    return 1;
}
// The replay statistics line (vka_exec.c, every 300 frames)
void vka_gbar_stats(char *b, size_t n, double frames) {
    vkgb_stats d = {GS.full - GS0.full, GS.narrow - GS0.narrow, GS.merged - GS0.merged, GS.settled - GS0.settled, GS.owed - GS0.owed, GS.indirect - GS0.indirect};
    GS0 = GS;
    if (frames <= 0 || !(d.full + d.narrow + d.merged)) { if (n) b[0] = 0; return; }
    snprintf(b, n, "game barriers outside a draw pass per frame: %.1f full, %.1f compute-to-compute, %.1f merged; barriers before other work after them %.1f pending, %.1f owed, %.1f for indirect reads (DM_VK_BAR_NARROW)",
             d.full / frames, d.narrow / frames, d.merged / frames, d.settled / frames, d.owed / frames, d.indirect / frames);
}
