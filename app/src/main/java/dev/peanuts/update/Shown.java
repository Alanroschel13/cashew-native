package dev.peanuts.update;

import java.util.regex.Pattern;

/** Cashew publishes distinct builds with a fourth version component. */
public final class Shown {
    private Shown() { }

    private static final Pattern HOTFIX = Pattern.compile("(\\d{1,6}\\.\\d{1,6}\\.\\d{1,6})\\.\\d{1,6}(?!\\d)");

    public static String version(String text) { return text; }

    /** An offered version that differs from the installed one only in the hotfix number: the update page calls it a Patch (UpdatePage.offered) */
    public static boolean patch(String offered, String installed) {
        return offered != null && installed != null && !offered.equals(installed) && HOTFIX.matcher(offered).replaceAll("$1").equals(HOTFIX.matcher(installed).replaceAll("$1"));
    }
}
