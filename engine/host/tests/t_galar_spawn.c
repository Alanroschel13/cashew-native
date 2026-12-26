// Sword / Shield's spawn distance option (DM_CASHEW_NEAR_SPAWN: galar_spawn.h, hle_fs.c near_spawn) on a made-up pack: the LZ4 reader and writer, the scaled distances, and
// the pack the game reads from "rom:" with the option off, on, with a mod's own pack, and with a file that is not a pack
#include "../hle_fs.c"

struct dm_flags g_flag;
uint64_t g_t0_ns;
uint64_t now_ns(void) { return 0; }
void dm_guest_write_prepare(void *a, size_t n) { (void)a; (void)n; }
static int checks, fails;
#define CHECK(c, text) do { checks++; int ok = !!(c); fails += !ok; if (!ok) printf("FAIL %s\n", text); } while (0)

static void p32(uint8_t *d, size_t o, uint32_t v) { memcpy(d + o, &v, 4); }
static void p16(uint8_t *d, size_t o, uint16_t v) { memcpy(d + o, &v, 2); }
// a table at t with its vtable of nf fields at vt; field i at t + 4 + 4 * k
static void table(uint8_t *d, size_t vt, size_t t, int nf) { p16(d, vt, (uint16_t)(4 + 2 * nf)); p16(d, vt + 2, 64); p32(d, t, (uint32_t)(t - vt)); }
static void field(uint8_t *d, size_t vt, size_t t, int i, int k, uint32_t v) { p16(d, vt + 4 + 2 * (size_t)i, (uint16_t)(4 + 4 * k)); p32(d, t + 4 + 4 * (size_t)k, v); }
enum { SHAPE = 0x280, RADIUS = SHAPE + 4, ZN = 0x300 };
static void zone(uint8_t *d) {   // one zone with one spawner whose activation shape has radius 100
    memset(d, 0, ZN); p32(d, 0, 0x60);
    table(d, 0x10, 0x60, 30); field(d, 0x10, 0x60, 0, 0, 0x80 - 0x64); field(d, 0x10, 0x60, 2, 1, 0x90 - 0x68);
    p32(d, 0x80, 1); p32(d, 0x84, 0x100 - 0x84);                       // the zones
    p32(d, 0x90, 6); memcpy(d + 0x94, "fel_01", 6);
    table(d, 0xb0, 0x100, 21); field(d, 0xb0, 0x100, 20, 0, 0x140 - 0x104);
    p32(d, 0x140, 1); p32(d, 0x144, 0x180 - 0x144);                    // its spawners
    table(d, 0x160, 0x180, 1); field(d, 0x160, 0x180, 0, 0, 0x200 - 0x184);
    table(d, 0x1c0, 0x200, 5); field(d, 0x1c0, 0x200, 3, 0, SHAPE - 0x204);
    table(d, 0x240, SHAPE, 11); float r = 100; uint32_t v; memcpy(&v, &r, 4); field(d, 0x240, SHAPE, 4, 0, v);
}
static size_t pack(uint8_t *o) {   // two files: the zone (LZ4) and 9 bytes stored as they are
    uint8_t z[ZN]; zone(z); memset(o, 0, 0x80); memcpy(o, "GFLXPACK", 8); p32(o, 0x10, 2); p32(o, 0x18, 0x30);
    size_t n = gs_lz4_lit(z, ZN, o + 0x80), b = (0x80 + n + 15) & ~(size_t)15;
    p16(o, 0x32, 2); p32(o, 0x34, ZN); p32(o, 0x38, (uint32_t)n); p32(o, 0x40, 0x80);
    memset(o + 0x80 + n, 0, b - 0x80 - n); memcpy(o + b, "unchanged", 9); p32(o, 0x4c, 9); p32(o, 0x50, 9); p32(o, 0x58, (uint32_t)b);
    return b + 9;
}
static float radius(const uint8_t *p, size_t n) {   // file 0's radius, -1: not a pack
    uint8_t z[ZN]; if (n < 0x80 || memcmp(p, "GFLXPACK", 8) || gs_lz4_dec(p + gs_u32(p, 0x40), gs_u32(p, 0x38), z, ZN) != ZN) return -1;
    if (memcmp(p + gs_u32(p, 0x58), "unchanged", 9)) return -2;
    float r; memcpy(&r, z + RADIUS, 4); return r;
}
static void put(const char *root, const void *d, size_t n) {
    char p[1200]; snprintf(p, sizeof p, "%s/" NEAR_SPAWN_PACK, root); for (char *q = p + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(p, 0755); *q = '/'; }
    FILE *f = fopen(p, "wb"); if (!f || fwrite(d, 1, n, f) != n || fclose(f)) { perror(p); exit(2); }
}
static size_t game_reads(uint8_t *b, size_t cap) {   // mounts rom as the game does and reads the pack
    uint64_t h; size_t got = 0; int64_t n = 0;
    if (h_fs_MountRom("rom", NULL, 0) || h_fs_OpenFile(&h, "rom:/" NEAR_SPAWN_PACK, 1)) return 0;
    if (!h_fs_GetFileSize(&n, h) && (size_t)n <= cap) h_fs_ReadFile(&got, h, 0, b, (size_t)n);
    h_fs_CloseFile(h); h_fs_Unmount("rom"); return got;
}
int main(void) {
    uint8_t m[] = {0x42, 'a', 'b', 'c', 'd', 4, 0, 0x10, 'z'}, o[16]; CHECK(gs_lz4_dec(m, sizeof m, o, sizeof o) == 11 && !memcmp(o, "abcdabcdabz", 11), "LZ4: an overlapping match");
    static uint8_t pk[4096], got[8192]; size_t n = pack(pk), g; CHECK(radius(pk, n) == 100, "the made-up pack");
    char t[600], rom[700], home[700], mod[700], cmd[800]; const char *tmp = getenv("TMPDIR"); snprintf(t, sizeof t, "%s/t_galar_spawn.XXXXXX", tmp && *tmp ? tmp : "/tmp"); if (!mkdtemp(t)) return 2;
    snprintf(rom, sizeof rom, "%s/rom", t); snprintf(home, sizeof home, "%s/home", t); snprintf(mod, sizeof mod, "%s/mod", t); mkdir(rom, 0755); mkdir(home, 0755); mkdir(mod, 0755);
    put(rom, pk, n); setenv("DM_ROMFS", rom, 1); setenv("HOME", home, 1); unsetenv("DM_ROMFS_OVERLAY"); unsetenv("DM_CASHEW_NEAR_SPAWN");
    g = game_reads(got, sizeof got); CHECK(g == n && !memcmp(got, pk, n), "off: the game's own pack");
    setenv("DM_CASHEW_NEAR_SPAWN", "0", 1); g = game_reads(got, sizeof got); CHECK(g == n && !memcmp(got, pk, n), "0: the game's own pack");
    setenv("DM_CASHEW_NEAR_SPAWN", "1", 1);
    for (int i = 0; i < 2; i++) { g = game_reads(got, sizeof got); float r = radius(got, g); CHECK(r > 69.99f && r < 70.01f, "on: 70 % once, at each start"); }
    uint8_t own[4096]; char p[1200]; snprintf(p, sizeof p, "%s/" NEAR_SPAWN_PACK, rom); FILE *f = fopen(p, "rb"); CHECK(f && fread(own, 1, sizeof own, f) == n && !memcmp(own, pk, n), "the player's file is unchanged"); if (f) fclose(f);
    put(mod, "a mod's own pack", 16); setenv("DM_ROMFS_OVERLAY", mod, 1); g = game_reads(got, sizeof got); CHECK(g == 16 && !memcmp(got, "a mod's own pack", 16), "a mod's own pack wins");
    unsetenv("DM_ROMFS_OVERLAY"); put(rom, "not a pack", 10); g = game_reads(got, sizeof got); CHECK(g == 10 && !memcmp(got, "not a pack", 10), "not a pack: served as it is");
    // every cut of the pack is refused or read, never past its end (the address sanitizer build says)
    for (size_t k = 0; k < n; k++) { uint8_t *c = malloc(k ? k : 1), *out; size_t on; memcpy(c, pk, k); gs_scale_pack(c, k, 0.7f, &out, &on); free(out); free(c); }
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", t); if (system(cmd)) return 2;
    printf("t_galar_spawn: %d checks, %d failed\n", checks, fails); return fails != 0;
}
