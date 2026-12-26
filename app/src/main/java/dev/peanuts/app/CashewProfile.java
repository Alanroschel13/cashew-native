package dev.peanuts.app;

import java.util.Map;
import java.util.Locale;

/** Defaults only on the X6 family. Never change the user's saved settings. */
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

    static void defaults(Map<String, String> env, String id, boolean x6) {
        if (!x6 || !supported(id)) return;
        env.putIfAbsent("DM_VK_PSO_SLOTS", "3");
        if (letsGo(id)) {
            env.putIfAbsent("DM_VK_CHUNK_PASS", "0");
            env.putIfAbsent("PN_LOCK_SPIN", "40");
            env.putIfAbsent("DM_CORE_PREEMPT", "1");
        }
    }
}
