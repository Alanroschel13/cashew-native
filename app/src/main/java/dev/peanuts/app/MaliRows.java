package dev.peanuts.app;

import android.content.Context;

/** Game settings › Advanced on an Arm GPU (Mali, Immortalis): the switches that help on Arm's own driver, by name. Each is an Advanced switch kept for the game; Auto leaves it to the host */
final class MaliRows {
    private MaliRows() {}

    /** Whether the phone's own driver is Arm's, from what the readiness check or the launcher's GLES probe found */
    static boolean here(Context c) { return dev.peanuts.ui.MaliDriver.arm(Prefs.facts(c, Recommend.SYSTEM)); }

    static void add(MainActivity a, Game g, Runnable done, java.util.function.Consumer<Ui.Setting> add) {
        if (!here(a)) return;
        add.accept(row(a, g, done, "⚙", "Background pipeline slots", "DM_VK_PSO_SLOTS",
                new String[] {"1", "2", "3", "4"}, new String[] {"1", "2", "3", "4"},
                "Limits concurrent pipeline builds. Lower this if memory runs low."));
        if (CashewProfile.letsGo(g.titleId)) {
            add.accept(row(a, g, done, "⏱", "Short lock wait", "PN_LOCK_SPIN",
                    new String[] {"Off", "20 µs", "40 µs"}, new String[] {"0", "20", "40"},
                    "Wait briefly before putting a game thread to sleep. Can increase power use."));
            add.accept(row(a, g, done, "↔", "Same-core preemption", "DM_CORE_PREEMPT",
                    new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Check for runnable threads on the same core after a system call."));
        }
        add.accept(row(a, g, done, "⚫", "Black dot fix", "DM_VK_NAN_FIX", new String[] {"Off", "What shaders write", "Writes and texture reads"}, new String[] {"0", "1", "2"},
                "Removes black dots and blocks on a Mali GPU. From the next start."));
        add.accept(row(a, g, done, "🧱", "BC texture conversion", "DM_VK_BC_DECODE", new String[] {"Off", "Every BC format", "Smaller, lower quality"}, new String[] {"0", "1", "2"},
                "For textures this GPU cannot read. Smaller helps when memory runs out. From the next start."));
        add.accept(row(a, g, done, "✂️", "Split long passes", "DM_VK_CHUNK_PASS", new String[] {"Off", "Every 80 draws", "Every 150 draws", "Every 300 draws"}, new String[] {"0", "80", "150", "300"},
                "Sends long frames to the GPU in parts. Fewer draws a part can stop a GPU reset. From the next start."));
        add.accept(row(a, g, done, "🚧", "Overlap render passes", "DM_VK_BAR_PASS", new String[] {"Off", "On"}, new String[] {"0", "1"},
                "Lets the GPU start a pass before the last one is done. Turn off if objects flicker. From the next start."));
        add.accept(row(a, g, done, "📋", "Keep small copies in the pass", "DM_VK_COPY_DEFER", new String[] {"Off", "Inside a pass", "Across passes"}, new String[] {"0", "1", "2"},
                "Fewer passes in Pokémon Sword and Shield. Turn off if lighting or reflections look wrong. From the next start."));
        add.accept(row(a, g, done, "🪞", "Join reflection passes", "DM_VK_LAYERED", new String[] {"Off", "On"}, new String[] {"0", "1"},
                "Draws the sides of a reflection together: less GPU work in the Wild Area. Turn off if reflections look wrong. From the next start."));
        add.accept(row(a, g, done, "🎨", "Layers drawn at a time", "DM_VK_LAYER_CAP", new String[] {"All at once", "8 at a time"}, new String[] {"0", "8"},
                "Fixes black scenes in Pokémon Scarlet and Violet on a Mali GPU. From the next start."));
        if (CashewProfile.captures(g.titleId)) add.accept(row(a, g, done, "🧍", "Join character skinning", "DM_VK_TF_JOIN", new String[] {"Off", "On"}, new String[] {"0", "1"},
                "Less waiting on the GPU in Legends: Arceus, Scarlet and Violet. Turn off if characters or grass look broken. From the next start."));
        if (CashewProfile.paldea(g.titleId) || CashewProfile.galar(g.titleId)) add.accept(row(a, g, done, "🕒", "Real speed above 30 fps", "DM_FPS_STEP_VSYNC", new String[] {"Off", "On"}, new String[] {"0", "1"},
                "Keeps the game from running in slow motion when the frame rate stays below your limit. From the next start."));
        if (CashewProfile.paldea(g.titleId)) add.accept(row(a, g, done, "🛟", "Clear finished textures", "DM_VK_SLOT_DEAD", new String[] {"Off", "On"}, new String[] {"0", "1"},
                "Stops the GPU from reading textures the game has let go, which can close the game. From the next start."));
        if (CashewProfile.galar(g.titleId)) {
            add.accept(row(a, g, done, "🏟️", "Gyms at 30 fps", "DM_CASHEW_GYM_30", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Gym battles stop for good at 60 fps. Goes back to your frame rate outside. From the next start."));
            add.accept(row(a, g, done, "🔎", "Smallest 3D size", "DM_CASHEW_SCENE_MIN", new String[] {"50 %", "60 %", "70 %", "85 %"}, new String[] {"50", "60", "70", "85"},
                    "How far the automatic 3D size may go down. Higher is sharper and slower in crowded places. From the next start."));
            add.accept(row(a, g, done, "⏱", "3D scale response", "DM_CASHEW_SCENE_POLICY",
                    new String[] {"Original", "Timed", "Timed + margin", "Timed + margin + thermal"}, new String[] {"0", "1", "2", "3"},
                    "Experimental. Requires automatic 3D scale on 1.3.2. Restart the game. Auto keeps the original response."));
            add.accept(row(a, g, done, "🏙️", "Draw commands in fast memory", "DM_NVN_CMD_SHADOW", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Less processor work in the cities of Pokémon Sword and Shield. Uses up to 96 MB. From the next start."));
            add.accept(row(a, g, done, "🗂️", "Join texture copies", "DM_VK_COPY_RUN", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Less waiting on the GPU in the cities of Pokémon Sword and Shield. Turn off if textures look wrong. From the next start."));
            add.accept(row(a, g, done, "🧱", "Fast texture loading", "DM_VK_TEX_BULK", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Shorter stops when new places and characters appear in Pokémon Sword and Shield. From the next start."));
            add.accept(row(a, g, done, "📦", "Texture memory ready ahead", "DM_VK_IMG_AHEAD", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Takes memory for textures before a frame needs it. Uses up to 64 MB more. From the next start."));
            add.accept(row(a, g, done, "🏃", "Processor speed for the game", "DM_VK_ADPF_GAME", new String[] {"Off", "Steady", "Higher"}, new String[] {"0", "75", "60"},
                    "Asks Android for faster cores when the game itself runs late. Uses more power. From the next start."));
            add.accept(row(a, g, done, "🧠", "Game on every fast core", "DM_CPU_GAME_STRONG", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Shares the fastest core with the game. Needs Use fast cores. From the next start."));
            add.accept(row(a, g, done, "🪶", "On-screen buttons on small cores", "DM_CPU_UI_SMALL", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Leaves the fast cores to the game. Needs Use fast cores. From the next start."));
            add.accept(row(a, g, done, "🛟", "Buttons drawn without the GPU", "DM_UI_CPU", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Keeps the on-screen buttons and menus out of the graphics driver, where the game closed by itself. Menus lose shadows and some round corners. From the next start."));
            add.accept(row(a, g, done, "🧊", "Copy only the depth in use", "DM_VK_DEPTH_PART", new String[] {"Off", "On"}, new String[] {"0", "1"},
                    "Less GPU work when the 3D resolution is lowered. Needs Compressed screen textures. Turn off if shadows, water or fog look wrong. From the next start."));
            add.accept(row(a, g, done, "⏫", "Game threads first", "DM_CPU_GAME_NICE", new String[] {"Off", "On"}, new String[] {"0", "-8"},
                    "The game waits less for a processor core. Needs Processor speed for the game. From the next start."));
            add.accept(row(a, g, done, "🗜️", "Compressed screen textures", "DM_VK_IMG_FAMILY", new String[] {"Off", "On"}, new String[] {"1", "0"},
                    "Less memory traffic for the GPU. Turn off if the picture shows blocks or wrong colors. From the next start."));
            add.accept(row(a, g, done, "✂️", "Draw only the part in use", "DM_VK_RP_AREA_MIN", new String[] {"Off", "On"}, new String[] {"16777216", "500000"},
                    "Less GPU work when the 3D resolution is lowered. Turn off if parts of the picture are missing. From the next start."));
        }
    }

    private static Ui.Setting row(MainActivity a, Game g, Runnable done, String emoji, String title, String env, String[] names, String[] values, String note) {
        String own = AdvancedSettings.own(a, env, g.titleId), now = AdvancedSettings.effective(a, env, g.titleId);
        String[] labels = new String[names.length + 1];
        java.util.Map<String, String> defaults = new java.util.HashMap<>();
        CashewProfile.defaults(defaults, g.titleId, Prefs.strongByDefault());
        int preset = java.util.Arrays.asList(values).indexOf(defaults.get(env));
        labels[0] = preset < 0 ? "Auto" : "Auto · " + names[preset];
        System.arraycopy(names, 0, labels, 1, names.length);
        int at = own == null ? 0 : java.util.Arrays.asList(values).indexOf(own) + 1, shown = now == null ? 0 : java.util.Arrays.asList(values).indexOf(now) + 1;
        return new Ui.Setting(a, emoji, title, v -> new dev.peanuts.ui.Sheet(a).setTitle(title + " \u00b7 " + g.name).setSingleChoiceItems(labels, own != null && at == 0 ? -1 : at, (x, w) -> {
            AdvancedSettings.set(a, env, g.titleId, w == 0 ? null : values[w - 1]);
            x.dismiss();
            done.run();
        }).setNegativeButton("Cancel", null).show()).value(now != null && shown == 0 ? now : labels[shown]).note(note).chevron(a);
    }
}
