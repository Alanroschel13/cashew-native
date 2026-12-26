package dev.peanuts.app;

import java.util.Locale;

/** Cashew's own screens speak Portuguese on a phone set to it, English on any other */
public final class Say {
    private Say() {}

    public static String t(String en, String pt) { return "pt".equals(Locale.getDefault().getLanguage()) ? pt : en; }
}
