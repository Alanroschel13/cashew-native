// The 3D scene's own scale in Pokémon Sword and Shield 1.3.2, from X6 Native's dm/host/hle_resscale.c (GPL-3.0). The game draws its 3D scene into part of a full-size target
// (viewport and scissor times a factor) and stretches it to the screen; the text and the menus keep the full size. Its own controller only goes down to 0.8. The host lowers
// the factor the game asks for, in game memory, where the game itself draws below full size: its dynamic resolution (mode 1) and its fixed 0.8 (mode 2). A scene that pins full
// size keeps it (the menus with Pokémon models are misplaced at a lower one), and so does the background's near-zero request.
// This works on every graphics driver, also where the replay cannot make the game's render targets smaller (DM_RES_SCALE); while it does, the factor here stays the game's.
//
// DM_CASHEW_SCENE_SCALE: 0 or unset, off; 1, automatic (between 60 and 100 % by the GPU's time a frame, from 70 %; down to 50 % with the frame rate cap over 30); 0.35 to 0.99, held.
// Called on every present, on the game's thread: the game copies the requested factor at the end of the frame, so what is written here is what the next frame is drawn at.
// Fixed addresses: only on the two builds they were found in.
#include "hle.h"
#include <stdatomic.h>

// The graphics object's pointer (a global in main's bss), the requested factor in it; the controller's object, its mode and the override that wins while it is 3 or less
static const struct { const char *build, *what; uint64_t ptr, req, dyn_ptr, dyn_ctl, mode, ovr; } k_scene[] = {
    { "a16802625e7826bf83b6f9708e475b91", "Pokémon Shield 3D scene scale", 0x2636738, 0x85c0, 0x26365b8, 0xd0, 0x0, 0x2c },
    { "a3b75bcd3311385aeed67fbeeb79cbb7", "Pokémon Sword 3D scene scale",  0x2636738, 0x85c0, 0x26365b8, 0xd0, 0x0, 0x2c },
};
int dm_fps_target(void) __attribute__((weak));        // hle_fpslock.c: the frame rate cap now, 0 = none
float vka_gpu_frame_ms(void) __attribute__((weak));   // vka_fps.c: the GPU's time a frame, -1 without
int vka_scene_is_scaled(void) __attribute__((weak));  // vka_fps.c: the last scene's targets were made smaller by DM_RES_SCALE

static int rd(uint64_t a, void *out, size_t n) { return a >= 0x1000 && !plat_mem_read(a, out, n); }

// ---- The automatic scale: one step down when the GPU takes more than a 30 fps frame, one up after it had room for a while ----
#define SS_BUSY_MS 31.0f   // over it a frame misses 33.3 ms
#define SS_ROOM_MS 19.0f   // under it the next step's extra pixels fit
// With the frame rate cap over 30 (the player's 40, 45 or 60) the limits follow it: at 60 a frame is over from 15.5 ms on, and a step up waits until the bigger scene would fit if all
// of the GPU's time grew with it. With the 30 fps limits the scene stood at 100 % at a 60 cap: 18 to 23 ms of GPU time, 40 to 50 fps (Sword, POCO X6 Pro)
static const float k_step[] = {1.0f, 0.85f, 0.7f, 0.6f, 0.5f};
enum { SS_STEPS = 4, SS_STEPS_FAST = 5, SS_START = 2, SS_CALM = 5, SS_HOLD = 40 };
typedef struct { int i, calm, hold; } ss_auto;   // hold: checks to wait before going up again, after a step up that did not fit
static float ss_check(ss_auto *s, float ms, int cap_fps) {
    int fast = cap_fps > 30, steps = fast ? SS_STEPS_FAST : SS_STEPS; float busy = fast ? 930.0f / cap_fps : SS_BUSY_MS, room = SS_ROOM_MS;
    if (s->i >= steps) s->i = steps - 1;   // (the cap went back to 30)
    if (fast && s->i > 0) { float r = k_step[s->i] / k_step[s->i - 1]; room = busy * r * r; }
    if (s->hold > 0) s->hold--;
    if (!(ms > 0)) return k_step[s->i];   // no GPU time: as it is
    if (ms > busy) { if (s->i < steps - 1) { if (s->calm < 0) s->hold = SS_HOLD; s->i++; } s->calm = 0; }
    else if (ms < room && !s->hold && s->i > 0) { if (s->calm < 0) s->calm = 0; if (++s->calm >= SS_CALM) { s->i--; s->calm = -SS_CALM; } }   // (negative: just went up, on trial)
    else if (s->calm < 0) s->calm++;
    else s->calm = 0;
    return k_step[s->i];
}

static _Atomic uint32_t g_drawn;   // float bits: the factor the scene is drawn at, 0 while it is not known
float dm_scene_scale(void) { uint32_t b = atomic_load(&g_drawn); float f; memcpy(&f, &b, sizeof f); return b ? f : 1.0f; }

// The factor to write: what the game asks, under the cap, where the game's mode lets its scene go below full size
static float ss_want(float game, int mode, float cap) { return (mode == 1 || mode == 2) && game >= 0.05f && game > cap ? cap : game; }

void dm_scene_scale_tick(void) {
    static int state = -1, k, automatic, was = -2, nlog; static float cap = 1, game = -1, wrote = -1; static uint8_t *base; static ss_auto A = {SS_START, 0, 0}; static uint32_t n;
    if (!state) return;
    if (state < 0) {
        const char *e = getenv("DM_CASHEW_SCENE_SCALE"); float v = e ? (float)atof(e) : 0;
        state = 0;
        if (!(v > 0)) return;
        if (v < 0.35f || v > 1) { LOG("[RED] DM_CASHEW_SCENE_SCALE=%s: must be 0, 1 or 0.35 to 0.99; off", e); return; }
        for (int i = 0; i < g_nmod; i++) if (!strcmp(g_mod[i].name, "main")) for (k = 0; k < 2; k++) if (!strcmp(g_mod[i].build_id, k_scene[k].build)) { base = g_mod[i].base; break; }
        if (!base) { LOG("scene scale: not a build it knows (DM_CASHEW_SCENE_SCALE); the game's own"); return; }
        automatic = v == 1; cap = automatic ? k_step[SS_START] : v; state = 1;
        LOG("main: %s: %s, from %.0f %% (DM_CASHEW_SCENE_SCALE)", k_scene[k].what, automatic ? "automatic" : "held", cap * 100);
    }
    uint64_t obj, sys, ctl; float cur; int32_t m, o; int mode = -1;
    if (!rd((uint64_t)(uintptr_t)(base + k_scene[k].ptr), &obj, sizeof obj) || !obj || !rd(obj + k_scene[k].req, &cur, sizeof cur)) return;   // not created yet
    if (rd((uint64_t)(uintptr_t)(base + k_scene[k].dyn_ptr), &sys, sizeof sys) && sys && rd(sys + k_scene[k].dyn_ctl, &ctl, sizeof ctl) && ctl
        && rd(ctl + k_scene[k].mode, &m, sizeof m) && rd(ctl + k_scene[k].ovr, &o, sizeof o)) mode = o > 3 ? m : o;
    if (cur != wrote) game = cur;   // the game wrote it since
    if (!(game > 0 && game <= 1.0f)) { wrote = cur; return; }   // an unexpected value: left alone
    int other = vka_scene_is_scaled && vka_scene_is_scaled();
    if (automatic && ++n % 60 == 0 && (mode == 1 || mode == 2) && !other && vka_gpu_frame_ms) {
        int fps = dm_fps_target ? dm_fps_target() : 30;
        float c = ss_check(&A, vka_gpu_frame_ms(), fps > 0 ? fps : 60);
        if (c != cap) { if (nlog < 60) { nlog++; LOG("scene scale: %.0f %% → %.0f %%", cap * 100, c * 100); } cap = c; }
    }
    if (mode != was) { if (nlog < 60) { nlog++; LOG("scene scale: the game's mode %d → %d, it asks %.2f%s", was, mode, game, other ? "; DM_RES_SCALE holds the scene" : mode == 1 || mode == 2 ? "" : ": full size kept"); } was = mode; }
    float want = other ? game : ss_want(game, mode, cap);
    if (cur != want) { uint32_t *p = (uint32_t *)(uintptr_t)(obj + k_scene[k].req), w; memcpy(&w, &want, sizeof w); dm_guest_write_prepare(p, sizeof *p); __atomic_store_n(p, w, __ATOMIC_RELAXED); }
    wrote = want;
    uint32_t b; memcpy(&b, &want, sizeof b); atomic_store(&g_drawn, want >= 0.05f ? b : 0);
}
