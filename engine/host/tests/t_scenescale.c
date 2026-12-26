// hle_scenescale.c on a main in miniature: which requests are lowered, the game's own put back, and the automatic steps
#include "../hle_scenescale.c"
#include <assert.h>
#include <sys/mman.h>
static module_t mods[1]; module_t *g_mod = mods; int g_nmod;
void dm_guest_write_prepare(void *p, size_t n) { (void)p; assert(n == 4); }
int plat_mem_read(uint64_t a, void *out, size_t n) { memcpy(out, (const void *)(uintptr_t)a, n); return 0; }
static float g_ms = 40; static int g_scaled;
float vka_gpu_frame_ms(void) { return g_ms; }
int vka_scene_is_scaled(void) { return g_scaled; }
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
    assert(*req == 0.6f);
    g_ms = 25; for (int i = 0; i < 1200; i++) dm_scene_scale_tick(); assert(*req == 0.6f);   // between the two: it stays
    g_ms = 15; for (int i = 0; i < 300; i++) dm_scene_scale_tick(); assert(*req == 0.7f);
    g_ms = 33; for (int i = 0; i < 60; i++) dm_scene_scale_tick(); assert(*req == 0.6f);   // it did not fit: back, and no try for a while
    g_ms = 15; for (int i = 0; i < 1800; i++) dm_scene_scale_tick(); assert(*req == 0.6f);
    for (int i = 0; i < 3600; i++) dm_scene_scale_tick(); assert(*req > 0.6f);
    g_ms = -1; float f = *req; for (int i = 0; i < 600; i++) dm_scene_scale_tick(); assert(*req == f);   // no GPU time
    return 0;
}
