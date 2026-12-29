// hle_scenescale.c on a main in miniature: which requests are lowered, the game's own put back, and the automatic steps
#include "../hle_scenescale.c"
#include <assert.h>
#include <sys/mman.h>
static module_t mods[1]; module_t *g_mod = mods; int g_nmod;
void dm_guest_write_prepare(void *p, size_t n) { (void)p; assert(n == 4); }
int plat_mem_read(uint64_t a, void *out, size_t n) { memcpy(out, (const void *)(uintptr_t)a, n); return 0; }
static float g_ms = 40; static int g_scaled;
float vka_gpu_frame_ms(void) { return g_ms; }
static int g_cap = 30; int dm_fps_target(void) { return g_cap; }
int vka_scene_is_scaled(void) { return g_scaled; }
static float over(ss_auto *s, float ms, int cap) { float r = 0; for (int i = 0; i < SS_OVER; i++) r = ss_check(s, ms, cap); return r; }   // a load that lasts
int main(int argc, char **argv) {
    const char *v = argc > 1 ? argv[1] : "1"; int known = argc < 3;
    uint8_t *base = mmap(NULL, 0x2700000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); assert(base != MAP_FAILED);
    static uint8_t obj[0x9000], sys[0x100], ctl[0x40];
    g_nmod = 1; strcpy(g_mod[0].name, "main"); g_mod[0].base = base; strcpy(g_mod[0].build_id, known ? k_scene[1].build : "00000000000000000000000000000000");
    float *req = (float *)(obj + 0x85c0); int32_t *mode = (int32_t *)ctl, *ovr = (int32_t *)(ctl + 0x2c);
    setenv("DM_CASHEW_SCENE_SCALE", v, 1); *req = 1; *mode = 1; *ovr = 4;
    dm_scene_scale_tick(); assert(*req == 1);   // no graphics object yet
    *(uint64_t *)(base + 0x2636738) = (uint64_t)(uintptr_t)obj; *(uint64_t *)(base + 0x26365b8) = (uint64_t)(uintptr_t)sys; *(uint64_t *)(sys + 0xd0) = (uint64_t)(uintptr_t)ctl;
    dm_scene_scale_tick();
    if (!known || !strcmp(v, "0")) { assert(*req == 1 && dm_scene_scale() == 1); return 0; }
    float c = strcmp(v, "1") ? (float)atof(v) : 0.7f;
    assert(*req == c && dm_scene_scale() == c);
    *req = 0.8f; dm_scene_scale_tick(); assert(*req == (c < 0.8f ? c : 0.8f));   // the game's controller asked 0.8
    *mode = 0; *req = 1; dm_scene_scale_tick(); assert(*req == 1);   // a scene that pins full size
    *mode = 1; dm_scene_scale_tick(); assert(*req == c);
    *mode = 0; dm_scene_scale_tick(); assert(*req == 1);   // ours left over: the game's request again
    *mode = 1; *ovr = 3; *req = 0.001f; dm_scene_scale_tick(); assert(*req == 0.001f);   // the background
    *ovr = 4; *req = 1; dm_scene_scale_tick(); assert(*req == c);
    g_scaled = 1; dm_scene_scale_tick(); assert(*req == 1);   // DM_RES_SCALE made the targets smaller: not twice
    g_scaled = 0; dm_scene_scale_tick(); assert(*req == c);
    for (int i = 0; i < 600; i++) dm_scene_scale_tick();   // 40 ms: down to the last step
    if (c != 0.7f || strcmp(v, "1")) { assert(*req == c); return 0; }
    assert(*req == 0.5f);
    g_ms = 25; for (int i = 0; i < 1200; i++) dm_scene_scale_tick(); assert(*req == 0.5f);   // between the two: it stays
    g_ms = 15; for (int i = 0; i < 300; i++) dm_scene_scale_tick(); assert(*req == 0.6f);
    g_ms = 28; for (int i = 0; i < 120; i++) dm_scene_scale_tick(); assert(*req == 0.6f);   // two checks over the time: not yet
    g_ms = 25; for (int i = 0; i < 60; i++) dm_scene_scale_tick(); g_ms = 28; for (int i = 0; i < 120; i++) dm_scene_scale_tick(); assert(*req == 0.6f);   // one in between: the count starts again
    for (int i = 0; i < 60; i++) dm_scene_scale_tick(); assert(*req == 0.5f);   // it did not fit: back, and no try for a while
    g_ms = 15; for (int i = 0; i < 1800; i++) dm_scene_scale_tick(); assert(*req == 0.5f);
    for (int i = 0; i < 3600; i++) dm_scene_scale_tick(); assert(*req > 0.5f);
    g_ms = -1; float f = *req; for (int i = 0; i < 600; i++) dm_scene_scale_tick(); assert(*req == f);   // no GPU time
    ss_auto a = {0, 0, 0, 0};   // a 60 cap: 20 ms is too long there and fine at 30
    assert(ss_check(&a, 20, 30) == 1.0f && over(&a, 20, 60) == 0.85f && over(&a, 17, 60) == 0.7f && over(&a, 15, 60) == 0.7f);
    for (int i = 0; i < 200; i++) assert(ss_check(&a, 12, 60) == 0.7f);   // 0.85 would take up to 17.7 ms
    for (int i = 0; i < 4; i++) ss_check(&a, 9, 60);
    assert(ss_check(&a, 9, 60) == 0.85f);
    ss_auto b = {0, 0, 0, 0}; for (int i = 0; i < 15; i++) ss_check(&b, 40, 60);
    assert(b.i == 4 && ss_check(&b, 25, 30) == 0.5f);
    ss_auto h = {0, 0, 0, 0}; assert(ss_check(&h, 24.4f, 30) == 1.0f);   // Sword's crowded places on a cool phone: full size; hot, at 70 %: a step down
    h.i = 2; assert(over(&h, 28, 30) == 0.6f && ss_check(&h, 25.5f, 30) == 0.6f);
    ss_auto c45 = {1, 0, 0, 0}; assert(over(&c45, 20, 45) == 0.85f && over(&c45, 21, 45) == 0.7f);
    assert(ss_last(NULL) == 4 && ss_last("50") == 4 && ss_last("60") == 3 && ss_last("65") == 2 && ss_last("70") == 2 && ss_last("85") == 1 && ss_last("100") == 0 && ss_last("20") == 4 && ss_last("x") == 4);
    g_last = ss_last("60"); ss_auto m = {2, 0, 0, 0}; for (int i = 0; i < 30; i++) ss_check(&m, 40, 60);
    assert(m.i == 3);
    return 0;
}
