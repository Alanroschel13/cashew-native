package dev.peanuts.controllers;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

/** The PC keyboard of the Controllers page: whether games take it as a controller, its keys (KeyMap), and which key events are a keyboard's */
public final class PcKeyboard {
    private PcKeyboard() {}

    private static SharedPreferences of(Context c) {
        @SuppressWarnings("deprecation") int mode = Context.MODE_MULTI_PROCESS;   // the game reads it in its own process, as PadPrefs
        return c.getSharedPreferences("controllers", mode);
    }

    /** On unless the player turned it off: without a keyboard it does nothing */
    public static boolean on(Context c) { return of(c).getBoolean("keyboard", true); }
    public static void on(Context c, boolean on) { of(c).edit().putBoolean("keyboard", on).commit(); }

    public static KeyMap map(Context c) { return KeyMap.parse(of(c).getString("keyboard_keys", "")); }
    public static void map(Context c, KeyMap m) { of(c).edit().putString("keyboard_keys", m.spec()).commit(); }

    /** The names on a Brazilian keyboard (ABNT2): Android does not say which one is connected, so the app's language decides */
    public static boolean brazil() { return "pt".equals(java.util.Locale.getDefault().getLanguage()); }

    /**
     * The key (scan code) of a PC keyboard's event, 0 for any other event. A keyboard has letters (KEYBOARD_TYPE_ALPHABETIC), or is Android's own virtual one,
     * through which a computer sends its keys over adb. A controller that also says it is a keyboard keeps its arrows: they are its D-pad
     */
    public static int key(KeyEvent e) {
        int s = e.getSource();
        if (has(s, InputDevice.SOURCE_GAMEPAD) || has(s, InputDevice.SOURCE_JOYSTICK)) return 0;
        InputDevice d = e.getDevice();
        boolean virtual = e.getDeviceId() == android.view.KeyCharacterMap.VIRTUAL_KEYBOARD;
        if (!virtual && (d == null || d.getKeyboardType() != InputDevice.KEYBOARD_TYPE_ALPHABETIC)) return 0;
        int k = e.getKeyCode() == KeyEvent.KEYCODE_ESCAPE ? KeyMap.ESC : KeyMap.keyOf(e.getScanCode(), e.getKeyCode());
        boolean arrow = k == KeyMap.UP || k == KeyMap.DOWN || k == KeyMap.LEFT || k == KeyMap.RIGHT;
        return arrow && d != null && PadPrefs.gamepad(d) ? 0 : k;
    }

    private static boolean has(int source, int what) { return (source & what) == what; }

    /** The name of a keyboard connected by USB or Bluetooth, null for none */
    public static String connected() {
        for (int id : InputDevice.getDeviceIds()) if (keyboard(InputDevice.getDevice(id))) return InputDevice.getDevice(id).getName();
        return null;
    }

    private static boolean keyboard(InputDevice d) {
        return d != null && !d.isVirtual() && d.isExternal() && d.getKeyboardType() == InputDevice.KEYBOARD_TYPE_ALPHABETIC
                && d.getMotionRange(MotionEvent.AXIS_X, InputDevice.SOURCE_JOYSTICK) == null;
    }

    /** One line: how the keys lie, or that it is off */
    public static String summary(Context c) {
        if (!on(c)) return "Off. Games do not take a keyboard";
        KeyMap m = map(c);
        boolean br = brazil();
        if (!m.spec().isEmpty()) return "On, with your own keys";
        return "On. " + label(m, "LS_UP", br) + " " + label(m, "LS_LEFT", br) + " " + label(m, "LS_DOWN", br) + " " + label(m, "LS_RIGHT", br) + " to move, "
                + label(m, "X", br) + " " + label(m, "Y", br) + " " + label(m, "B", br) + " " + label(m, "A", br) + " for X Y B A";
    }

    private static String label(KeyMap m, String target, boolean br) { return KeyMap.label(m.key(java.util.Arrays.asList(KeyMap.TARGETS).indexOf(target)), br); }
}
