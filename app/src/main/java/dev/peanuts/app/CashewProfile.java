package dev.peanuts.app;

import java.util.Map;
import java.util.Locale;

/** Defaults only on the X6 family. A choice made for one game wins over them; the main screen's defaults for every game do not (CashewAuto). */
final class CashewProfile {
    private CashewProfile() {}

    static boolean letsGo(String id) {
        return "010003F003A34000".equalsIgnoreCase(id) || "0100187003A36000".equalsIgnoreCase(id);
    }

    static boolean supported(String id) {
        if (id == null) return false;
        switch (id.toUpperCase(Locale.ROOT)) {
            case "0100ABF008968000": case "01008DB008C2C000": // Sword and Shield
            case "01001F5010DFA000": // Arceus
            case "0100A3D008C5C000": case "01008F6008C5E000": // Scarlet and Violet
                return true;
            default: return letsGo(id);
        }
    }

    static boolean galar(String id) {   // Sword and Shield
        return "0100ABF008968000".equalsIgnoreCase(id) || "01008DB008C2C000".equalsIgnoreCase(id);
    }

    static boolean paldea(String id) {   // Scarlet and Violet
        return "0100A3D008C5C000".equalsIgnoreCase(id) || "01008F6008C5E000".equalsIgnoreCase(id);
    }

    static boolean arceus(String id) { return "01001F5010DFA000".equalsIgnoreCase(id); }

    /** Games whose log showed one render pass and two waits for every transform feedback capture: 66 a frame in Arceus, up to 104 in Scarlet */
    static boolean captures(String id) { return arceus(id) || paldea(id); }

    /** The game options (game.tsv `option` rows) that start on */
    static boolean option(String env) { return "DM_CASHEW_LIGHT_SHADOWS".equals(env) || "DM_CASHEW_NEAR_SPAWN".equals(env) || "DM_CASHEW_SCENE_SCALE".equals(env); }

    /** The resolution scale in quarters (ResScale) a game starts with, 0 for none: X6 Native ran the Wild Area at 30 fps with the scene at 1344x756; 0.75x is 1440x810 */
    static int scale(String id, boolean x6) { return x6 && galar(id) ? 3 : 0; }

    /** Handheld (720p, then the upscaler) unless the player chose: Scarlet and Violet on X6 took 53 ms of GPU time a frame docked and 38 to 45 handheld */
    static boolean handheld(String id, boolean x6) { return x6 && paldea(id); }

    static void defaults(Map<String, String> env, String id, boolean x6) {
        if (!x6 || !supported(id)) return;
        env.putIfAbsent("DM_VK_PSO_SLOTS", "3");
        // The NaN fix on every texture read costs each pixel several vector operations a read. X6 Native needed it in Scarlet and Violet only: the others keep the
        // guard on what a shader writes
        if (!paldea(id)) env.putIfAbsent("DM_VK_NAN_FIX", "1");
        if (captures(id)) env.putIfAbsent("DM_VK_TF_JOIN", "1");   // vka_tf.c; seen in no other game, so no other gets it
        if (paldea(id)) {
            env.putIfAbsent("DM_FPS_STEP_VSYNC", "1");   // reported slow at a cap of 60 (0.2.3.32); X6 Native gave these games whole refreshes. A cap of 30 or less is left as it is
            env.putIfAbsent("DM_VK_SLOT_DEAD", "1");   // vka_tex_desc.c: the game ended on a GPU read of memory that was gone (0.2.3.32)
        }
        if (galar(id)) {   // Motostoke: 20 us of every draw outside the draw itself, and 62 texture copies a frame with a full wait each; in no other game's log
            env.putIfAbsent("DM_NVN_CMD_SHADOW", "1");   // nvn_cmdshadow.h
            env.putIfAbsent("DM_VK_COPY_RUN", "1");   // vka_copyrun.h
            // the Wild Area filters two reflection cubes a frame, 216 passes of one draw: 6.5 to 10.6 ms of its 22 to 28 (0.2.3.36). It was off since 0.2.3.24 for a crash that
            // came back at the same instruction without it (0.2.3.25), DM_UI_CPU's
            env.putIfAbsent("DM_VK_LAYERED", "1");   // vka_draw.c lay_on
            env.putIfAbsent("DM_FPS_STEP_VSYNC", "1");   // hle_fpslock.c ticks_step: the game steps by 1 / cap, so 37 fps at a 60 cap ran at 0.6 of its speed
            env.putIfAbsent("DM_VK_IMG_AHEAD", "1");   // vka_imgmem.c; DM_VK_TEX_BULK stays off: the same 38 MB took 251 ms with and without it
            // most frames of 42 to 90 ms had the GPU done and the game's own threads late, on cores near 1,900 of 3,200 MHz
            env.putIfAbsent("DM_VK_ADPF_GAME", "75");   // vka_gamehint.h; X6 Native's target
            env.putIfAbsent("DM_CPU_GAME_STRONG", "1");   // cpu_place.h
            // in the city each of its three busy threads waited 3 to 4 ms a frame for a core, beside 4 to 5 ms of the app's own drawing on those cores
            env.putIfAbsent("DM_CPU_UI_SMALL", "1");   // cpu_place.h
            env.putIfAbsent("DM_CPU_GAME_NICE", "-8");   // vka_perf.c
            // its 1920x1080 targets were made without framebuffer compression (AFBC), and every pass, clear and copy moved them whole with the scene at 960x540
            env.putIfAbsent("DM_VK_IMG_FAMILY", "0");   // vka_imgfam.h
            env.putIfAbsent("DM_VK_IMG_STORAGE_LATE", "1");   // vka_tex.c
            env.putIfAbsent("DM_VK_RP_AREA_MIN", "500000");   // vka_rparea.h
            env.putIfAbsent("DM_VK_DEPTH_PART", "1");   // vka_dcorner.h: five copies of its whole depth texture a frame, 3 of the city's 17 ms, with a quarter of it drawn on
            // twice (0.2.3.23 and .25) the game ended inside libGLES_mali.so at the same instruction on the app's RenderThread, which only draws the buttons and menus
            env.putIfAbsent("DM_UI_CPU", "1");   // GameActivity.onCreate
            env.putIfAbsent("DM_CASHEW_SCENE_MIN", "50");   // hle_scenescale.c: 60 (0.2.3.36) held the Wild Area at 22 to 28 ms of GPU time
            env.putIfAbsent("DM_CASHEW_GYM_30", "1");   // galar_gym.h: at a 60 cap a gym battle stops for good (0.2.3.30), at 30 it plays
            env.putIfAbsent("DM_VK_CHUNK_PASS", "400");   // the scene's 320 draws in one pass: each cut stored and loaded its targets once more
        }
        if (letsGo(id)) {
            env.putIfAbsent("DM_VK_CHUNK_PASS", "0");
            env.putIfAbsent("PN_LOCK_SPIN", "40");
            env.putIfAbsent("DM_CORE_PREEMPT", "1");
        }
    }
}
