// The 30 fps hold in Sword and Shield's gyms (galar_gym.h): which files name a gym, and when the hold ends
#include "../galar_gym.h"
#include <assert.h>
#include <stdio.h>
#define S 1000000000ull
int main(void) {
    assert(gg_kind("rom:/bin/archive/field/area/shader/a_t0301_g0110.gfpak") == GG_GYM);
    assert(gg_kind("rom:/bin/archive/chara/data/ob/mdl/ob0041_00_stadiumcrowda.gfpak") == GG_GYM);
    assert(gg_kind("rom:/bin/archive/field/area/shader/a_t0301.gfpak") == GG_AREA);
    assert(gg_kind("rom:/bin/archive/field/area/shader/a_c0101_i0201.gfpak") == GG_AREA);
    assert(gg_kind("rom:/bin/archive/field/area/shader/a_btl27_t0101.gfpak") == GG_BATTLE);
    assert(gg_kind("rom:/bin/archive/field/area/shader/TA_performance.gfpak") == GG_NONE);
    assert(gg_kind("rom:/bin/battle/waza/model/x.bnsh_vsh") == GG_BATTLE && gg_kind("rom:/bin/appli/battle_intro/bin/battle_intro_00.arc") == GG_BATTLE);
    assert(gg_kind("save:/main") == GG_NONE && gg_kind("rom:/bin/appli/bag/bin/bag_00.arc") == GG_NONE);
    gg_state s = {0};
    gg_file(&s, GG_BATTLE, S); gg_file(&s, GG_AREA, S); assert(!gg_held(&s, 90 * S));   // a wild battle and the way back: never held
    gg_file(&s, GG_GYM, 100 * S); assert(gg_held(&s, 100 * S) && gg_held(&s, 5000 * S));   // for as long as the gym lasts
    gg_file(&s, GG_AREA, 5000 * S); gg_file(&s, GG_BATTLE, 5005 * S); assert(gg_held(&s, 9000 * S));   // the battle loads its scene
    gg_file(&s, GG_AREA, 9000 * S); assert(gg_held(&s, 9019 * S) && !gg_held(&s, 9020 * S));   // out in the town
    gg_file(&s, GG_AREA, 9100 * S); gg_file(&s, GG_GYM, 9101 * S); assert(gg_held(&s, 9999 * S));   // either order on the way in
    puts("galar gym: OK"); return 0;
}
