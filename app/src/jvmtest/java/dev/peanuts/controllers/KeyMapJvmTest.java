package dev.peanuts.controllers;

import java.util.Arrays;
import java.util.HashSet;
import java.util.Set;

/** KeyMap on the JVM (tests/test_pc_keyboard.py): the usual keys by their place, the map as kept, a key given to another target, and the keys held as sticks */
public final class KeyMapJvmTest {
    private static void eq(Object got, Object want, String what) { if (!want.equals(got)) throw new AssertionError(what + ": " + got + ", not " + want); }
    private static int t(String target) { return Arrays.asList(KeyMap.TARGETS).indexOf(target); }
    private static String keys(KeyMap m, boolean brazil, String... targets) {
        StringBuilder b = new StringBuilder();
        for (String s : targets) b.append(b.length() == 0 ? "" : " ").append(KeyMap.label(m.key(t(s)), brazil));
        return b.toString();
    }

    public static void main(String[] a) {
        KeyMap m = KeyMap.parse("");
        eq(keys(m, true, "LS_UP", "LS_LEFT", "LS_DOWN", "LS_RIGHT"), "W A S D", "move");
        eq(keys(m, true, "X", "Y", "B", "A"), "P L \u00c7 ~", "the right hand on ABNT2: X above, Y left, B below, A right");
        eq(keys(m, false, "X", "Y", "B", "A"), "P L ; '", "the same places on a US keyboard");
        Set<Integer> seen = new HashSet<>();
        for (int i = 0; i < KeyMap.TARGETS.length; i++) {
            eq(seen.add(m.key(i)) && m.key(i) != 0, true, "one key each: " + KeyMap.TARGETS[i]);
            eq(m.target(m.key(i)), i, "and back");
            eq(KeyMap.code(i) == 0, KeyMap.TARGETS[i].startsWith("LS_") || KeyMap.TARGETS[i].startsWith("RS_"), "only the sticks' directions are no buttons");
        }

        // the place decides, not the letter Android gives it; without a scan code the key code does
        eq(KeyMap.keyOf(39, 76), 39, "the key after L, whatever the layout calls it");
        eq(KeyMap.keyOf(0, 74), 39, "sent by a computer: by its key code");
        eq(KeyMap.keyOf(304, 96), 0, "a gamepad's A is no key of a keyboard");
        eq(KeyMap.keyOf(115, 24), 0, "nor is volume up");
        eq(KeyMap.keyOf(0, 0), 0, "nothing");
        eq(KeyMap.keyOf(KeyMap.ESC, 111), 0, "Esc is the game menu's");

        // kept as text
        eq(m.spec(), "", "the usual keys are not kept");
        eq(m.assign(t("A"), 36), true, "J becomes A");
        eq(m.key(t("A")), 36, "A is J");
        eq(m.target(40), -1, "~ is free now");
        eq(m.assign(t("B"), 36), true, "J becomes B");
        eq(m.key(t("A")), 39, "A takes the key B had");
        eq(m.assign(t("B"), 304), false, "no gamepad button");
        eq(m.assign(t("B"), KeyMap.ESC), false, "nor Esc");
        KeyMap k = KeyMap.parse(m.spec());
        eq(k.spec(), m.spec(), "read back");
        eq(KeyMap.parse("junk,A=x,B=999,=3").spec(), "", "nonsense leaves the usual keys");
        KeyMap c = KeyMap.parse("A=17");
        eq(c.key(t("A")), 17, "W is A");
        eq(c.key(t("LS_UP")), 0, "so it is not up as well");
        eq(KeyMap.label(c.key(t("LS_UP")), true), "None", "and its line says so");
        eq(KeyMap.parse(c.spec()).key(t("LS_UP")), 0, "no key stays no key");

        // the sticks: two keys make a diagonal, of two opposite ones the last counts, and letting it go gives the other back
        KeyMap.Held h = new KeyMap.Held();
        eq(h.set(t("LS_UP"), true), true, "W");
        eq(h.set(t("LS_UP"), true), false, "its repeats change nothing");
        eq(Arrays.toString(h.sticks()), "[0.0, -1.0, 0.0, 0.0]", "up");
        h.set(t("LS_RIGHT"), true);
        eq(Arrays.toString(h.sticks()), "[1.0, -1.0, 0.0, 0.0]", "up and right");
        h.set(t("LS_LEFT"), true);
        eq(Arrays.toString(h.sticks()), "[-1.0, -1.0, 0.0, 0.0]", "left pressed last");
        h.set(t("LS_LEFT"), false);
        eq(Arrays.toString(h.sticks()), "[1.0, -1.0, 0.0, 0.0]", "right again");
        h.set(t("LS_RIGHT"), false); h.set(t("LS_UP"), false); h.set(t("RS_DOWN"), true); h.set(t("RS_LEFT"), true);
        eq(Arrays.toString(h.sticks()), "[0.0, 0.0, -1.0, 1.0]", "the camera's own");
        System.out.println("ok");
    }
}
