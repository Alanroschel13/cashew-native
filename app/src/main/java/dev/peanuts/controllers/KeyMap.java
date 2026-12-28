package dev.peanuts.controllers;

import java.util.Arrays;

/**
 * A PC keyboard as a controller: which key is which part of the Switch controller (pure Java, so KeyMapJvmTest checks it on the JVM). A key is known by its scan
 * code (Linux's, what Android reports of a USB or Bluetooth keyboard), which is its place on the keyboard: the letters Android prints there change with the
 * layout chosen in its settings, the place does not. So the four keys of the right hand (P above, L, the two after it) are P L Ç ~ on a Brazilian keyboard
 * and P L ; ' on a US one. A key event without a scan code (a computer that sends its keys through adb) is found by its key code.
 */
public final class KeyMap {
    /** What a key can be: the left stick, the face buttons, the shoulders, + and −, the right stick, the D-pad, the sticks pressed */
    public static final String[] TARGETS = {"LS_UP", "LS_DOWN", "LS_LEFT", "LS_RIGHT", "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "PLUS", "MINUS",
            "RS_UP", "RS_DOWN", "RS_LEFT", "RS_RIGHT", "UP", "DOWN", "LEFT", "RIGHT", "LS", "RS"};
    private static final String[] NAMES = {"Left stick up", "Left stick down", "Left stick left", "Left stick right", "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "\u2212",
            "Right stick up", "Right stick down", "Right stick left", "Right stick right", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "Left stick press", "Right stick press"};
    private static final String[] MARKS = {"L\u2191", "L\u2193", "L\u2190", "L\u2192", "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "\u2212",
            "R\u2191", "R\u2193", "R\u2190", "R\u2192", "\u2191", "\u2193", "\u2190", "\u2192", "LS", "RS"};
    /** The Android gamepad key each one is sent as, 0 for a stick's direction (HOST_MAP names the buttons for the host) */
    private static final int[] CODES = {0, 0, 0, 0, 96, 97, 99, 100, 102, 103, 104, 105, 108, 109, 0, 0, 0, 0, 19, 20, 21, 22, 106, 107};
    /** W A S D; ~ Ç P L by their place in the diamond (A right, B bottom, X top, Y left); Q E, left Shift, Space, Enter, Backspace; the arrows; T G F H; C V */
    private static final int[] DEFAULT = {17, 31, 30, 32, 40, 39, 25, 38, 16, 18, 42, 57, 28, 14, 103, 108, 105, 106, 20, 34, 33, 35, 46, 47};

    /** The Button mapping the host keeps for the keyboard: every button is what its name says, whatever the player mapped for controllers */
    public static final String HOST_MAP = "BUTTON_A=A,BUTTON_B=B,BUTTON_X=X,BUTTON_Y=Y,BUTTON_L1=L,BUTTON_R1=R,BUTTON_L2=ZL,BUTTON_R2=ZR,BUTTON_THUMBL=LS,BUTTON_THUMBR=RS,"
            + "BUTTON_START=PLUS,BUTTON_SELECT=MINUS,DPAD_UP=UP,DPAD_DOWN=DOWN,DPAD_LEFT=LEFT,DPAD_RIGHT=RIGHT";

    public static final int ESC = 1, ENTER = 28, UP = 103, LEFT = 105, RIGHT = 106, DOWN = 108;

    /** The keys of a keyboard: scan code, Android key code, the name on a US keyboard, on a Brazilian one (ABNT2) when it differs. Esc is not among them: it opens the game menu */
    private static final Object[][] KEYS = {
            {2, 8, "1"}, {3, 9, "2"}, {4, 10, "3"}, {5, 11, "4"}, {6, 12, "5"}, {7, 13, "6"}, {8, 14, "7"}, {9, 15, "8"}, {10, 16, "9"}, {11, 7, "0"}, {12, 69, "-"}, {13, 70, "="},
            {14, 67, "Backspace"}, {15, 61, "Tab"}, {16, 45, "Q"}, {17, 51, "W"}, {18, 33, "E"}, {19, 46, "R"}, {20, 48, "T"}, {21, 53, "Y"}, {22, 49, "U"}, {23, 37, "I"}, {24, 43, "O"},
            {25, 44, "P"}, {26, 71, "[", "\u00b4"}, {27, 72, "]", "["}, {28, 66, "Enter"}, {29, 113, "Ctrl"}, {30, 29, "A"}, {31, 47, "S"}, {32, 32, "D"}, {33, 34, "F"}, {34, 35, "G"},
            {35, 36, "H"}, {36, 38, "J"}, {37, 39, "K"}, {38, 40, "L"}, {39, 74, ";", "\u00c7"}, {40, 75, "'", "~"}, {41, 68, "`", "'"}, {42, 59, "Shift"}, {43, 73, "\\", "]"},
            {44, 54, "Z"}, {45, 52, "X"}, {46, 31, "C"}, {47, 50, "V"}, {48, 30, "B"}, {49, 42, "N"}, {50, 41, "M"}, {51, 55, ","}, {52, 56, "."}, {53, 76, "/", ";"},
            {54, 60, "Right Shift"}, {55, 155, "Num *"}, {56, 57, "Alt"}, {57, 62, "Space"}, {58, 115, "Caps Lock"}, {59, 131, "F1"}, {60, 132, "F2"}, {61, 133, "F3"}, {62, 134, "F4"},
            {63, 135, "F5"}, {64, 136, "F6"}, {65, 137, "F7"}, {66, 138, "F8"}, {67, 139, "F9"}, {68, 140, "F10"}, {71, 151, "Num 7"}, {72, 152, "Num 8"}, {73, 153, "Num 9"},
            {74, 156, "Num -"}, {75, 148, "Num 4"}, {76, 149, "Num 5"}, {77, 150, "Num 6"}, {78, 157, "Num +"}, {79, 145, "Num 1"}, {80, 146, "Num 2"}, {81, 147, "Num 3"}, {82, 144, "Num 0"},
            {83, 158, "Num ."}, {86, 0, "\\"}, {87, 141, "F11"}, {88, 142, "F12"}, {89, 217, "/"}, {96, 160, "Num Enter"}, {97, 114, "Right Ctrl"}, {98, 154, "Num /"}, {100, 58, "Alt Gr"},
            {102, 122, "Home"}, {103, 19, "\u2191"}, {104, 92, "Page Up"}, {105, 21, "\u2190"}, {106, 22, "\u2192"}, {107, 123, "End"}, {108, 20, "\u2193"}, {109, 93, "Page Down"},
            {110, 124, "Insert"}, {111, 112, "Delete"}, {121, 159, "Num ,"}};

    private final int[] scan;   // by TARGETS, 0 for no key

    private KeyMap(int[] scan) { this.scan = scan; }

    /** The map kept as text (spec): what it does not name, or names wrongly, has its usual key, unless another has that key already */
    public static KeyMap parse(String spec) {
        int[] s = new int[TARGETS.length];
        boolean[] said = new boolean[s.length];
        for (String e : spec == null ? new String[0] : spec.split(",")) {
            int eq = e.indexOf('='), t = eq < 0 ? -1 : Arrays.asList(TARGETS).indexOf(e.substring(0, eq).trim());
            if (t < 0 || said[t]) continue;
            int k;
            try { k = Integer.parseInt(e.substring(eq + 1).trim()); } catch (NumberFormatException x) { continue; }
            if (k != 0 && (row(k) == null || has(s, k))) continue;
            s[t] = k;
            said[t] = true;
        }
        for (int t = 0; t < s.length; t++) if (!said[t] && !has(s, DEFAULT[t])) s[t] = DEFAULT[t];
        return new KeyMap(s);
    }

    private static boolean has(int[] s, int k) { for (int x : s) if (x == k) return true; return false; }

    /** As kept: "" while every key is the usual one */
    public String spec() {
        if (Arrays.equals(scan, DEFAULT)) return "";
        StringBuilder b = new StringBuilder();
        for (int t = 0; t < scan.length; t++) b.append(t == 0 ? "" : ",").append(TARGETS[t]).append('=').append(scan[t]);
        return b.toString();
    }

    /** The key of a target (scan code), 0 for none */
    public int key(int target) { return scan[target]; }

    /** What a key is, -1 for nothing */
    public int target(int key) { for (int t = 0; t < scan.length; t++) if (key != 0 && scan[t] == key) return t; return -1; }

    /** The target gets the key; what had that key takes the one the target had. False for a key that cannot be one */
    public boolean assign(int target, int key) {
        if (row(key) == null) return false;
        int other = target(key);
        if (other >= 0) scan[other] = scan[target];
        scan[target] = key;
        return true;
    }

    public static String name(int target) { return NAMES[target]; }
    /** A few characters for the drawing of the keyboard */
    public static String mark(int target) { return MARKS[target]; }
    /** The Android gamepad key it is sent as, 0 for a direction of a stick */
    public static int code(int target) { return CODES[target]; }

    /** The key of an event by its scan code, else by its key code (none reported); 0 for a key that is not a keyboard's, Esc included */
    public static int keyOf(int scanCode, int keyCode) {
        if (scanCode != 0) return row(scanCode) == null ? 0 : scanCode;
        for (Object[] r : KEYS) if (keyCode != 0 && (Integer) r[1] == keyCode) return (Integer) r[0];
        return 0;
    }

    /** The name printed on a key; brazil: on an ABNT2 keyboard */
    public static String label(int key, boolean brazil) {
        Object[] r = row(key);
        return r == null ? "None" : (String) (brazil && r.length > 3 ? r[3] : r[2]);
    }

    private static Object[] row(int key) { for (Object[] r : KEYS) if ((Integer) r[0] == key) return r; return null; }

    /** The keys held now, as the sticks: of two opposite directions the one pressed last counts */
    public static final class Held {
        private final int[] order = new int[TARGETS.length];   // 0: not held; else the higher the later
        private int next = 1;

        /** A direction pressed or let go; true when that changed something */
        public boolean set(int target, boolean down) {
            if (down == order[target] > 0) return false;
            order[target] = down ? next++ : 0;
            return true;
        }

        /** Left x, left y, right x, right y: -1..1, down and right positive, as a gamepad's axes */
        public float[] sticks() { return new float[] {axis(2, 3), axis(0, 1), axis(16, 17), axis(14, 15)}; }

        private float axis(int less, int more) { return order[less] == order[more] ? 0 : order[less] > order[more] ? -1 : 1; }
    }
}
