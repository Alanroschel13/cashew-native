// Pokémon Sword and Shield at the game's own 30 fps inside gyms and stadiums (DM_CASHEW_GYM_30; hle_fs.c tells the files, hle_fpslock.c holds the rate).
// A gym battle at a 60 fps cap stops for good: the game goes on drawing and the battle does not move, and a cap of 30 set after that does not free it. At 30 from before the
// battle it plays. So the rate has to be there when the place loads. The game names its places in its files: a gym is bin/archive/field/area/.../a_<town>_g<number>, the scenes
// of the other battles are a_btl.. and a_bt.., and every stadium has its crowd's models (ob004?_00_stadiumcrowd?).
// Leaving: another area's file, and nothing of a gym or a battle for GG_QUIET after it. A battle opens its own scene and files too, all close together, so that is no leaving.
#pragma once
#include <stdint.h>
#include <string.h>
#define GG_QUIET 20000000000ull   // ns
enum { GG_NONE, GG_AREA, GG_BATTLE, GG_GYM };
typedef struct { int in; uint64_t leave; } gg_state;   // leave: when the hold ends, 0 = nothing seen that ends it

static inline int gg_kind(const char *path) {
    const char *b = strstr(path, "bin/"); if (!b) return GG_NONE;
    if (strstr(b, "stadiumcrowd")) return GG_GYM;
    if (!strncmp(b, "bin/archive/field/area", 22)) {
        const char *n = strrchr(b, '/') + 1;
        if (strncmp(n, "a_", 2)) return GG_NONE;
        if (!strncmp(n, "a_bt", 4)) return GG_BATTLE;
        const char *g = strstr(n, "_g");
        return g && g[2] >= '0' && g[2] <= '9' ? GG_GYM : GG_AREA;
    }
    return !strncmp(b, "bin/battle/", 11) || !strncmp(b, "bin/archive/battle/", 19) || !strncmp(b, "bin/appli/battle", 16) ? GG_BATTLE : GG_NONE;
}
static inline void gg_file(gg_state *s, int kind, uint64_t now) {
    if (kind == GG_GYM) { s->in = 1; s->leave = 0; }
    else if (!s->in) return;
    else if (kind == GG_BATTLE) s->leave = 0;
    else if (kind == GG_AREA) s->leave = now + GG_QUIET;
}
static inline int gg_held(gg_state *s, uint64_t now) { if (s->in && s->leave && now >= s->leave) *s = (gg_state){0}; return s->in; }
