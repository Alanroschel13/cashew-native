// The 3D scene's own scale in Pokémon Sword and Shield 1.3.2, from X6 Native's dm/host/hle_resscale.c (GPL-3.0). The game draws its 3D scene into part of a full-size target
// (viewport and scissor times a factor) and stretches it to the screen; the text and the menus keep the full size. Its own controller only goes down to 0.8. The host lowers
// the factor the game asks for, in game memory, where the game itself draws below full size: its dynamic resolution (mode 1) and its fixed 0.8 (mode 2). A scene that pins full
// size keeps it (the menus with Pokémon models are misplaced at a lower one), and so does the background's near-zero request.
// This works on every graphics driver, also where the replay cannot make the game's render targets smaller (DM_RES_SCALE); while it does, the factor here stays the game's.
//
// DM_CASHEW_SCENE_MIN: the smallest size automatic goes to, in % (50 to 100, 50 when unset).
// DM_CASHEW_SCENE_SCALE: 0 or unset, off; 1, automatic (between 50 and 100 % by the GPU's time a frame, from 70 %); 0.35 to 0.99, held.
// Called on every present, on the game's thread: the game copies the requested factor at the end of the frame, so what is written here is what the next frame is drawn at.
// Fixed addresses: only on the two builds they were found in.
#include "hle.h"
#include <stdatomic.h>
#include <time.h>
#include "scene_clock.h"
uint64_t vka_frame(void) __attribute__((weak));
int vka_scene_thermal(void) __attribute__((weak));
float vka_scene_samples(uint64_t, uint64_t, uint64_t *) __attribute__((weak));

// The graphics object's pointer (a global in main's bss), the requested factor in it; the controller's object, its mode and the override that wins while it is 3 or less
static const struct { const char *build, *what; uint64_t ptr, req, dyn_ptr, dyn_ctl, mode, ovr; } k_scene[] = {
    { "a16802625e7826bf83b6f9708e475b91", "Pokémon Shield 3D scene scale", 0x2636738, 0x85c0, 0x26365b8, 0xd0, 0x0, 0x2c },
    { "a3b75bcd3311385aeed67fbeeb79cbb7", "Pokémon Sword 3D scene scale",  0x2636738, 0x85c0, 0x26365b8, 0xd0, 0x0, 0x2c },
};
int dm_fps_target(void) __attribute__((weak));        // hle_fpslock.c: the frame rate cap now, 0 = none
float vka_gpu_frame_ms(void) __attribute__((weak));   // vka_fps.c: the GPU's time a frame, -1 without
int vka_scene_is_scaled(void) __attribute__((weak));  // vka_fps.c: the last scene's targets were made smaller by DM_RES_SCALE

static int rd(uint64_t a, void *out, size_t n) { return a >= 0x1000 && !plat_mem_read(a, out, n); }

// ---- The automatic scale: one step down when the GPU takes too much of a frame at the frame rate cap, one up after it had room for a while ----
// At 30 fps a step down over 26 ms (it was 31): the picture is ready only 5 to 9 ms after the GPU's own time (the recording before it), so at 28 ms of GPU time many frames
// were late. Sword's crowded places on a hot POCO X6 Pro: 28 ms at 70 %, 24 to 29 fps. Cool, the same places take 24 ms and keep their size. Over 30 fps (the player's 40, 45
// or 60) 93 % of a frame. A step up waits until the bigger scene would fit if all of the GPU's time grew with it
#define SS_BUSY_30 26.0f
static const float k_step[] = {1.0f, 0.85f, 0.7f, 0.6f, 0.5f};
enum { SS_STEPS = 5, SS_START = 2, SS_CALM = 5, SS_HOLD = 40, SS_OVER = 3 };
// Steps down only after SS_OVER checks in a row over the time: with one, a menu, a new area or a battle's start took Sword from 70 to 50 % within two seconds and it came back
// 10 s later (20 changes in 6 minutes, 0.2.3.35), with the GPU at 11 of 15.5 ms on both sides
typedef struct { int i, calm, hold, over; } ss_auto;   // hold: checks to wait before going up again, after a step up that did not fit
static int g_last = SS_STEPS - 1;   // the last step automatic may take (DM_CASHEW_SCENE_MIN)
static int ss_last(const char *e) {   // from the smallest size in %; out of range or not a number: every step
    int v = e ? atoi(e) : 0, i = SS_STEPS - 1;
    if (v >= 50 && v <= 100) while (i > 0 && k_step[i] * 100 + 0.5f < (float)v) i--;
    return i;
}
static float ss_check(ss_auto *s, float ms, int cap_fps) {
    float busy = cap_fps > 30 ? 930.0f / cap_fps : SS_BUSY_30, room = 0;
    if (s->i > 0) { float r = k_step[s->i] / k_step[s->i - 1]; room = busy * r * r; }
    if (s->hold > 0) s->hold--;
    if (!(ms > 0)) return k_step[s->i];   // no GPU time: as it is
    if (ms > busy) {
        if (++s->over < SS_OVER) return k_step[s->i];   // (a trial's count stays, so a step up that did not fit is still known as one)
        s->over = 0;
        if (s->i < g_last) { if (s->calm < 0) s->hold = SS_HOLD; s->i++; }
        s->calm = 0;
        return k_step[s->i];
    }
    s->over = 0;
    if (ms < room && !s->hold && s->i > 0) { if (s->calm < 0) s->calm = 0; if (++s->calm >= SS_CALM) { s->i--; s->calm = -SS_CALM; } }   // (negative: just went up, on trial)
    else if (s->calm < 0) s->calm++;
    else s->calm = 0;
    return k_step[s->i];
}

static _Atomic uint32_t g_drawn;   // float bits: the factor the scene is drawn at, 0 while it is not known
float dm_scene_scale(void) { uint32_t b = atomic_load(&g_drawn); float f; memcpy(&f, &b, sizeof f); return b ? f : 1.0f; }

// The factor to write: what the game asks, under the cap, where the game's mode lets its scene go below full size
static float ss_want(float game, int mode, float cap) { return (mode == 1 || mode == 2) && game >= 0.05f && game > cap ? cap : game; }

void dm_scene_scale_tick(void) {
    static scene_clock timer;
    static int timed, margin, thermal;
    static int state = -1, k, automatic, was = -2, nlog; static float cap = 1, game = -1, wrote = -1; static uint8_t *base; static ss_auto A = {SS_START, 0, 0, 0}; static uint32_t n;
    if (!state) return;
    if (state < 0) {
        const char *e = getenv("DM_CASHEW_SCENE_SCALE"); float v = e ? (float)atof(e) : 0;
        state = 0;
        if (!(v > 0)) return;
        if (v < 0.35f || v > 1) { LOG("[RED] DM_CASHEW_SCENE_SCALE=%s: must be 0, 1 or 0.35 to 0.99; off", e); return; }
        for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main")) for (k = 0; k < 2; k++) if (!strcmp(g_mod[i].build_id, k_scene[k].build)) { base = g_mod[i].base; break; }
        if (!base) { LOG("scene scale: not a build it knows (DM_CASHEW_SCENE_SCALE); the game's own"); return; }
        const char *policy = getenv("DM_CASHEW_SCENE_POLICY");
        int level = policy && policy[0] >= '1' && policy[0] <= '3' && !policy[1] ? policy[0] - '0' : 0;
        timed = level && vka_frame && vka_scene_samples;
        margin = level >= 2;
        thermal = level >= 3 && vka_scene_thermal;
        g_last = ss_last(getenv("DM_CASHEW_SCENE_MIN")); if (A.i > g_last) A.i = g_last;
        automatic = v == 1; cap = automatic ? k_step[A.i] : v; state = 1;
        LOG("main: %s: %s, from %.0f %%, no smaller than %.0f %% (DM_CASHEW_SCENE_SCALE, DM_CASHEW_SCENE_MIN)", k_scene[k].what, automatic ? "automatic" : "held", cap * 100, (automatic ? k_step[g_last] : cap) * 100);
    }
    uint64_t obj, sys, ctl; float cur; int32_t m, o; int mode = -1;
    if (!rd((uint64_t)(uintptr_t)(base + k_scene[k].ptr), &obj, sizeof obj) || !obj || !rd(obj + k_scene[k].req, &cur, sizeof cur)) return;   // not created yet
    if (rd((uint64_t)(uintptr_t)(base + k_scene[k].dyn_ptr), &sys, sizeof sys) && sys && rd(sys + k_scene[k].dyn_ctl, &ctl, sizeof ctl) && ctl
        && rd(ctl + k_scene[k].mode, &m, sizeof m) && rd(ctl + k_scene[k].ovr, &o, sizeof o)) mode = o > 3 ? m : o;
    if (cur != wrote) game = cur;   // the game wrote it since
    if (!(game > 0 && game <= 1.0f)) { wrote = cur; return; }   // an unexpected value: left alone
    int other = vka_scene_is_scaled && vka_scene_is_scaled();
    int eligible = (mode == 1 || mode == 2) && !other;
    if (automatic && (timed || (++n % 60 == 0 && eligible && vka_gpu_frame_ms))) {
        int fps = dm_fps_target ? dm_fps_target() : 30;
        if (fps <= 0) fps = 60;
        float c = cap;
        if (!timed) c = ss_check(&A, vka_gpu_frame_ms(), fps);
        else {
            struct timespec ts;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            uint64_t now = (uint64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000, frame = vka_frame();
            if (scene_due(&timer, now, frame, fps, eligible)) {
                float ms = vka_scene_samples(timer.since, frame, &timer.since);
                float budget = fps <= 30 ? SS_BUSY_30 : (margin ? 840.0f : 930.0f) / fps;
                float ratio = A.i ? k_step[A.i] / k_step[A.i - 1] : 0;
                int warm = thermal && vka_scene_thermal() >= 2;
                int change = scene_decide(&timer, now, ms, budget, ratio, warm);
                if ((change > 0 && A.i > 0) || (change < 0 && A.i < g_last)) {
                    A.i -= change;
                    c = k_step[A.i];
                    timer.since = frame;
                    LOG("scene: %.2f ms GPU, budget %.2f ms, warm %d", ms, budget, warm);
                }
            }
        }
        if (c != cap) { static int nstep; if (nstep < 400) { nstep++; LOG("scene scale: %.0f %% → %.0f %% (GPU %.1f ms a frame, cap %d fps)", cap * 100, c * 100, vka_gpu_frame_ms ? vka_gpu_frame_ms() : -1, fps); } cap = c; }
    }
    if (mode != was) { if (nlog < 60) { nlog++; LOG("scene scale: the game's mode %d → %d, it asks %.2f%s", was, mode, game, other ? "; DM_RES_SCALE holds the scene" : mode == 1 || mode == 2 ? "" : ": full size kept"); } was = mode; }
    float want = other ? game : ss_want(game, mode, cap);
    if (cur != want) { uint32_t *p = (uint32_t *)(uintptr_t)(obj + k_scene[k].req), w; memcpy(&w, &want, sizeof w); dm_guest_write_prepare(p, sizeof *p); __atomic_store_n(p, w, __ATOMIC_RELAXED); }
    wrote = want;
    uint32_t b; memcpy(&b, &want, sizeof b); atomic_store(&g_drawn, want >= 0.05f ? b : 0);
}
