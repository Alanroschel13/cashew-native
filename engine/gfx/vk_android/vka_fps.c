// The frame rate the launcher's overlay shows (nxhost_fps, vk_android.h): the present thread counts each image it hands to the swapchain (vka_fps_note), the game's own
// frames apart from frames the frame generation made (vka_framegen.c), and publishes the counts once a second. Nothing is drawn here: the launcher reads the numbers through JNI,
// draws its text into a bitmap and hands it back (nxhost_overlay_set), and the present draws that into the game's images (vka_present.c ovl_draw). The log gets the same
// numbers every 15 s ("[vk] fps: ...")
#include "vka.h"
#include "vk_android.h"

static uint64_t g_win_t0, g_base_n, g_out_n, g_base_ns_sum, g_last_base, g_log_t;   // present thread only
static _Atomic uint32_t g_pub_base, g_pub_out, g_pub_ft;   // published: fps x 100, fps x 100, frame time in µs
static _Atomic uint64_t g_pub_t;                          // when they were published (now_ns)
static _Atomic int g_fg_state, g_fg_mult;                 // frame generation: 0 off, 1 generating, 2 on but not generating (warming up, paced out), -1 unavailable; frames per game frame

// What costs a tile GPU time between its passes, a game frame over the last window, for the overlay's rows on Arm's driver (a screenshot then tells whether the
// tile work of X6 Native is active): the scene's size, render passes, barriers that hold every stage back, the game's small buffer copies and those kept in the pass.
// The counters are the replay thread's, read here without a lock: a figure may be one frame off
extern uint64_t vka_n_rp; extern uint32_t vka_scene_wh; extern int vka_scene_rsc; uint64_t vka_gbar_whole_count(void); void vka_rp_copy_counts(uint64_t *in, uint64_t *taken);
static _Atomic uint32_t g_pub_tile[5];   // scene width << 16 | height; the others x 10
static _Atomic int g_scene_rsc; static _Atomic uint32_t g_scene_last;   // g_scene_last: the last scene seen, kept over a menu
static void avg_window(uint64_t frames);
void vka_exec_counts(uint64_t *ops, uint64_t *subs, uint64_t *rec_ns);
int vka_scene_is_scaled(void) { return atomic_load(&g_scene_rsc); }   // (hle_scenescale.c: not made smaller twice)
float dm_scene_scale(void) __attribute__((weak));   // hle_scenescale.c: the part of its target the game draws the scene into
static void tile_window(uint64_t frames) {
    static uint64_t p[4]; uint64_t c[4] = {vka_n_rp, vka_gbar_whole_count(), 0, 0}; vka_rp_copy_counts(&c[2], &c[3]);
    atomic_store(&g_pub_tile[0], V.driver_id == VK_DRIVER_ID_ARM_PROPRIETARY ? vka_scene_wh : 0); if (vka_scene_wh) { atomic_store(&g_scene_rsc, vka_scene_rsc); atomic_store(&g_scene_last, vka_scene_wh); } vka_scene_wh = 0;
    for (int i = 0; i < 4; i++) { atomic_store(&g_pub_tile[i + 1], frames ? (uint32_t)((c[i] - p[i]) * 10 / frames) : 0); p[i] = c[i]; }
}

void vka_fps_fg(int state, int mult) { atomic_store(&g_fg_state, state); atomic_store(&g_fg_mult, mult); }

void vka_fps_note(int shown, int generated) {
    if (!shown) return;
    uint64_t t = now_ns();
    if (!g_win_t0) g_win_t0 = t;
    g_out_n++;
    if (!generated) {
        if (g_last_base && t - g_last_base < 1000000000ull) g_base_ns_sum += t - g_last_base;
        g_last_base = t; g_base_n++;
    }
    uint64_t dt = t - g_win_t0;
    if (dt < 1000000000ull) return;
    double s = dt / 1e9;
    atomic_store(&g_pub_base, (uint32_t)(g_base_n / s * 100 + 0.5));
    atomic_store(&g_pub_out, (uint32_t)(g_out_n / s * 100 + 0.5));
    atomic_store(&g_pub_ft, g_base_n ? (uint32_t)(g_base_ns_sum / g_base_n / 1000) : 0);
    tile_window(g_base_n); if (V.driver_id == VK_DRIVER_ID_ARM_PROPRIETARY) avg_window(g_base_n);
    atomic_store(&g_pub_t, t);
    if (t - g_log_t >= 15000000000ull) {
        g_log_t = t;
        int st = atomic_load(&g_fg_state);
        VLOG("fps: %.1f game frames a second (%.1f ms), %.1f presented%s", g_base_n / s, g_base_n ? g_base_ns_sum / g_base_n / 1e6 : 0.0, g_out_n / s,
             st == 1 ? " (frame generation on)" : st == 2 ? " (frame generation on, not generating)" : st < 0 ? " (frame generation unavailable)" : "");
    }
    g_win_t0 = t; g_base_n = g_out_n = g_base_ns_sum = 0;
}

// The GPU's busy time a frame, averaged over up to 32 recent frames whose time is in (vka_exec.c reads two timestamps per submission; a frame's time is in 8 frames
// later): only when the overlay asks (twice a second), a few atomic loads a frame. -1 without GPU timestamps
uint64_t vka_frame(void); double gpb_gpu_ms(uint64_t f);
static float gpu_ms(void) {
    uint64_t f = vka_frame(); double sum = 0; int n = 0;
    for (uint64_t i = f > 41 ? f - 41 : 0; i + 9 <= f; i++) { double g = gpb_gpu_ms(i); if (g >= 0) { sum += g; n++; } }
    return n ? (float)(sum / n) : -1;
}
// Only completed samples after the last scale change. Do not reuse a window.
float vka_scene_samples(uint64_t first, uint64_t end, uint64_t *next) {
    double sum = 0;
    int count = 0;
    if (end > 41 && first < end - 41) first = end - 41;
    for (uint64_t i = first; i + 9 <= end; i++) {
        double ms = gpb_gpu_ms(i);
        if (ms > 0) { sum += ms; count++; *next = i + 1; }
    }
    return count ? (float)(sum / count) : -1;
}
float vka_gpu_frame_ms(void) { return gpu_ms(); }   // (hle_scenescale.c)

// The session report's GPU lines (dev.peanuts.ingame.Session): what the overlay's rows say, averaged over the last seconds of play (kept while the game is paused for the
// menu the report is asked from), the recording's CPU time, then the last timed frame (vka_gprof.c). "" on other drivers
int vka_gp_text(char *b, size_t n);
static _Atomic uint32_t g_avg[6];   // GPU ms, passes, barriers, copies, kept, recording ms: x 100, a running mean of about 10 seconds
static void avg_window(uint64_t frames) {
    static uint64_t rec0; static double m[6]; static int n; uint64_t ops, subs, rec; vka_exec_counts(&ops, &subs, &rec);
    double g = gpu_ms(), rms = frames ? (rec - rec0) / 1e6 / (double)frames : 0; rec0 = rec;
    if (!frames || g < 0) return;
    double c[6] = {g, atomic_load(&g_pub_tile[1]) / 10.0, atomic_load(&g_pub_tile[2]) / 10.0, atomic_load(&g_pub_tile[3]) / 10.0, atomic_load(&g_pub_tile[4]) / 10.0, rms};
    if (n < 10) n++;
    for (int i = 0; i < 6; i++) { m[i] += (c[i] - m[i]) / n; atomic_store(&g_avg[i], (uint32_t)(m[i] * 100 + 0.5)); }
}
__attribute__((visibility("default"))) void nxhost_gpu_report(char *b, size_t n) {
    if (n) b[0] = 0;
    if (V.driver_id != VK_DRIVER_ID_ARM_PROPRIETARY || !atomic_load(&g_avg[0])) return;
    uint32_t wh = atomic_load(&g_scene_last); double v[6]; for (int i = 0; i < 6; i++) v[i] = atomic_load(&g_avg[i]) / 100.0;
    float ss = dm_scene_scale && !vka_scene_is_scaled() ? dm_scene_scale() : 1;
    int l = snprintf(b, n, "GPU: %.1f ms a frame, recording %.1f ms\nScene: %dx%d, %.0f passes, %.0f barriers, copies %.0f of %.0f kept\n", v[0], v[5],
                     (int)((wh >> 16) * ss + 0.5f), (int)((wh & 0xffff) * ss + 0.5f), v[1], v[2], v[4], v[3]);
    if (l > 0 && (size_t)l < n) vka_gp_text(b + l, n - (size_t)l);
}

int nxhost_fps(float *out, int n) {
    float v[12];
    uint64_t t = atomic_load(&g_pub_t);
    int fresh = t && now_ns() - t < 2500000000ull;   // no present for 2.5 s (a load, the app in the background): nothing to show
    v[0] = fresh ? atomic_load(&g_pub_base) / 100.0f : 0;
    v[1] = fresh ? atomic_load(&g_pub_out) / 100.0f : 0;
    v[2] = fresh ? atomic_load(&g_pub_ft) / 1000.0f : 0;
    v[3] = (float)atomic_load(&g_fg_state);
    v[4] = (float)atomic_load(&g_fg_mult);
    v[5] = fresh && n > 5 ? gpu_ms() : -1;
    uint32_t wh = fresh ? atomic_load(&g_pub_tile[0]) : 0;
    float ss = dm_scene_scale && !vka_scene_is_scaled() ? dm_scene_scale() : 1;
    v[6] = (float)(int)((wh >> 16) * ss + 0.5f); v[7] = (float)(int)((wh & 0xffff) * ss + 0.5f);   // 0: not Arm's driver, or no scene drawn: no rows
    for (int i = 0; i < 4; i++) v[8 + i] = fresh ? atomic_load(&g_pub_tile[i + 1]) / 10.0f : 0;
    for (int i = 0; i < n && i < 12; i++) out[i] = v[i];
    return fresh;
}
