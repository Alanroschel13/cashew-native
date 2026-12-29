package dev.peanuts.app;

import android.content.Context;
import android.content.SharedPreferences;

import java.util.ArrayList;
import java.util.List;

/**
 * The settings Cashew holds on Auto for a game of the X6 profile on this phone (CashewProfile): what X6 Native found, put to work without the player turning anything on.
 * Auto wins over the main screen's defaults for every game; only a choice made in the game's own settings goes before it, and {@link #reset} takes those back. Settings
 * saved before this existed kept the profile from working, so they went back to Auto once ({@link #migrate}).
 */
public final class CashewAuto {
    private CashewAuto() {}

    static final String[] GAMES = {"0100ABF008968000", "01008DB008C2C000", "01001F5010DFA000", "010003F003A34000", "0100187003A36000", "0100A3D008C5C000", "01008F6008C5E000"};
    /** What Auto decides for a game: the launcher's own keys, and the switches of the Mali rows (MaliRows) */
    private static final String[] KEYS = {ResScale.KEY, ScreenMode.KEY, "fps_cap", "vk_pso_async", "render_pct", "opt_DM_CASHEW_SCENE_SCALE", "opt_DM_CASHEW_LIGHT_SHADOWS", "opt_DM_CASHEW_NEAR_SPAWN"};
    private static final String[] SWITCHES = {"DM_VK_PSO_SLOTS", "PN_LOCK_SPIN", "DM_CORE_PREEMPT", "DM_VK_NAN_FIX", "DM_VK_BC_DECODE", "DM_VK_CHUNK_PASS", "DM_VK_BAR_PASS",
            "DM_VK_COPY_DEFER", "DM_VK_LAYERED", "DM_VK_LAYER_CAP", "DM_VK_TF_JOIN", "DM_FPS_STEP_VSYNC", "DM_VK_SLOT_DEAD", "DM_NVN_CMD_SHADOW", "DM_VK_COPY_RUN", "DM_VK_TEX_BULK", "DM_VK_IMG_AHEAD", "DM_VK_ADPF_GAME", "DM_CPU_GAME_STRONG", "DM_CPU_UI_SMALL", "DM_UI_CPU", "DM_VK_DEPTH_PART", "DM_CPU_GAME_NICE", "DM_VK_IMG_FAMILY", "DM_VK_IMG_STORAGE_LATE", "DM_VK_RP_AREA_MIN", "DM_CASHEW_SCENE_SCALE", "DM_CASHEW_SCENE_POLICY", "DM_CASHEW_SCENE_MIN", "DM_CASHEW_GYM_30", "DM_CASHEW_NEAR_SPAWN", "DM_CASHEW_LIGHT_SHADOWS", "DM_RES_SCALE"};

    /** Whether this phone and this game have a profile */
    public static boolean here(String id) { return Prefs.strongByDefault() && CashewProfile.supported(id); }

    /** Whether the game's window is drawn by the processor, so the app's RenderThread never enters the GPU driver the game draws with (DM_UI_CPU, CashewProfile) */
    static boolean cpuWindow(Context c, String id) {
        String v = AdvancedSettings.effective(c, "DM_UI_CPU", id);
        if (v == null) { java.util.Map<String, String> d = new java.util.HashMap<>(); CashewProfile.defaults(d, id, Prefs.strongByDefault()); v = d.get("DM_UI_CPU"); }
        return "1".equals(v);
    }

    /** The smallest size of Sword and Shield's 3D scene, in % (DM_CASHEW_SCENE_MIN) */
    private static String low(Context c, String id) {
        String v = AdvancedSettings.effective(c, "DM_CASHEW_SCENE_MIN", id);
        if (v == null) { java.util.Map<String, String> d = new java.util.HashMap<>(); CashewProfile.defaults(d, id, Prefs.strongByDefault()); v = d.get("DM_CASHEW_SCENE_MIN"); }
        return v == null ? "50" : v;
    }

    /** How many of the game's settings the player holds away from Auto */
    public static int held(Context c, String id) {
        SharedPreferences p = Prefs.of(c);
        int n = 0;
        for (String k : KEYS) if (p.contains(Prefs.gameKey(k, id))) n++;
        for (String s : SWITCHES) if (AdvancedSettings.effective(c, s, id) != null) n++;
        return n;
    }

    /** Everything Auto decides back on Auto for the game (a switch set for every game as well, since it would go before the profile) */
    public static void reset(Context c, String id) {
        SharedPreferences.Editor e = Prefs.of(c).edit();
        for (String k : KEYS) e.remove(Prefs.gameKey(k, id));
        e.commit();
        for (String s : SWITCHES) { AdvancedSettings.set(c, s, id, null); AdvancedSettings.set(c, s, null, null); }
    }

    /** Once an install, before the launcher or a game reads a setting */
    static void migrate(Context c) {
        SharedPreferences p = Prefs.of(c);
        if (!Prefs.strongByDefault() || p.getInt("cashew_auto", 0) >= 1) return;
        for (String id : GAMES) reset(c, id);
        // the overlay as one line at the top centre: the table lay under the touch buttons, and the build's name over L3
        p.edit().putString("pn_overlay_style", "pill").remove("pn_overlay_corner").remove("pn_overlay_preset").remove("overlay_tag").putInt("cashew_auto", 1).commit();
    }

    /** One thing Auto holds: its name, the value the game starts with, and whether the player chose it */
    public static final class Line {
        public final String name, value;
        public final boolean own;
        Line(String name, String value, boolean own) { this.name = name; this.value = value; this.own = own; }
    }

    /** What the game starts with, in the order it matters for the frame rate */
    public static List<Line> lines(Context c, String id) {
        List<Line> out = new ArrayList<>();
        SharedPreferences p = Prefs.of(c);
        int cap = Prefs.limited(id) ? Prefs.paceCap(c, id) : Prefs.fpsCap(c, id);
        out.add(new Line(Say.t("Frame rate goal", "Meta de quadros"), cap > 0 ? cap + " fps" : Say.t("The game's", "A do jogo"), p.contains(Prefs.gameKey("fps_cap", id))));
        if (CashewProfile.galar(id)) {
            boolean on = Prefs.gameOption(c, id, "DM_CASHEW_SCENE_SCALE");
            out.add(new Line(Say.t("3D world", "Mundo 3D"), on ? Say.t(low(c, id) + " to 100 %", low(c, id) + " a 100 %") : "100 %", p.contains(Prefs.gameKey("opt_DM_CASHEW_SCENE_SCALE", id))));
            on = Prefs.gameOption(c, id, "DM_CASHEW_LIGHT_SHADOWS");
            out.add(new Line(Say.t("Shadows", "Sombras"), on ? Say.t("Light", "Leves") : Say.t("Full", "Completas"), p.contains(Prefs.gameKey("opt_DM_CASHEW_LIGHT_SHADOWS", id))));
            on = Prefs.gameOption(c, id, "DM_CASHEW_NEAR_SPAWN");
            out.add(new Line(Say.t("Wild Pokémon", "Pokémon selvagens"), on ? Say.t("Nearby", "Por perto") : Say.t("Full range", "Alcance total"), p.contains(Prefs.gameKey("opt_DM_CASHEW_NEAR_SPAWN", id))));
        }
        if (CashewProfile.paldea(id)) out.add(new Line(Say.t("Console mode", "Modo do console"), ScreenMode.mode(c, id) == 1 ? Say.t("Handheld, 720p", "Portátil, 720p") : Say.t("Docked, 1080p", "TV, 1080p"), ScreenMode.own(c, id)));
        int q = ResScale.quarters(c, id);
        out.add(new Line(Say.t("Render targets", "Resolução interna"), ResScale.shortName(q), ResScale.own(c, id)));
        out.add(new Line(Say.t("Shaders", "Shaders"), Prefs.psoAsync(c, id) ? Say.t("In the background", "Em segundo plano") : Say.t("Before drawing", "Antes de desenhar"), p.contains(Prefs.gameKey("vk_pso_async", id))));
        return out;
    }
}
