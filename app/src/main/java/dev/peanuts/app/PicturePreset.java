package dev.peanuts.app;

import android.content.Context;

/**
 * Game settings › Picture › Picture preset: Performance, Balanced or Quality in one choice, as the X6 Native apps have it. A preset only writes the game's own Resolution scale,
 * Upscaler and Background pipelines, so each of the three can still be changed after it (the row then says Custom) and Reset to defaults takes all back. From the next start.
 */
final class PicturePreset {
    private PicturePreset() {}

    static final String[] NAMES = {"Performance", "Balanced", "Quality"};
    private static final String[] LINES = {"Performance: 0.75x resolution, SGSR 1, shaders made in the background", "Balanced: the game's own resolution, SGSR 1, shaders made in the background",
            "Quality: 1.25x resolution, SGSR 1, no pop-in while shaders are made"};
    private static final int[] QUARTERS = {3, 4, 5};   // ResScale
    private static final boolean[] ASYNC = {true, true, false};

    /** The preset the game's settings match, -1 for none */
    static int current(Context c, String id) {
        for (int i = 0; i < NAMES.length; i++)
            if (ResScale.quarters(c, id) == QUARTERS[i] && Prefs.psoAsync(c, id) == ASYNC[i] && (Prefs.dlssGame(id) || GameUpscaler.mode(c, id) == GameUpscaler.MODE_DEFAULT)) return i;
        return -1;
    }

    /** null: the three settings follow their defaults again */
    static void set(Context c, String id, Integer i) {
        if (i == null) Prefs.of(c).edit().remove(Prefs.gameKey("vk_pso_async", id)).commit(); else Prefs.psoAsync(c, id, ASYNC[i]);
        ResScale.set(c, id, i == null ? null : QUARTERS[i]);
        if (!Prefs.dlssGame(id)) GameUpscaler.mode(c, id, i == null ? null : GameUpscaler.MODE_DEFAULT);   // a game on the DLSS stand-in keeps its own upscaler
    }

    static Ui.Setting row(MainActivity a, Game g, Runnable done) {
        String id = g.titleId;
        int now = current(a, id);
        return new Ui.Setting(a, "🎨", "Picture preset", v -> {
            String[] labels = {"Default (follows Settings)", LINES[0], LINES[1], LINES[2]};
            new dev.peanuts.ui.Sheet(a).setTitle("Picture preset \u00b7 " + g.name).setSingleChoiceItems(labels, now + 1, (x, w) -> {
                set(a, id, w == 0 ? null : w - 1);
                x.dismiss();
                done.run();
            }).setNegativeButton("Cancel", null).show();
        }).value(now < 0 ? "Custom" : NAMES[now]).note("Sets the resolution scale, the upscaler and background pipelines together. From the next start.").chevron(a);
    }
}
