package dev.peanuts.app;

import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

import dev.peanuts.controllers.KeyMap;
import dev.peanuts.controllers.PcKeyboard;

import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * A PC keyboard as a controller of the game (Settings › Controls › PC keyboard). Its keys become key and motion events of a device id of its own, as a USB
 * controller's do (UsbPad), and go through GameActivity's dispatchKeyEvent and dispatchGenericMotionEvent: players, the in-game menus, pause, the controller
 * applet. Every keyboard connected is this one controller. In an open menu the arrows and Enter are the D-pad and A, whatever they are in the game.
 * A key let go ends what its press began, also when the menu opened or the keys changed in between.
 */
final class KeyboardPad {
    /** Its device id: no Android device's (small positive numbers), below UsbPad's */
    static final int ID = 0x3F000001;
    static final PadOrder.Pad PAD = new PadOrder.Pad(ID, "pc-keyboard", "PC keyboard", true, false, 0);

    interface Host { void key(KeyEvent e); void motion(MotionEvent e); void gone(); }

    private final Host host;
    private KeyMap map;
    private boolean on;
    private final Map<Integer, Integer> held = new HashMap<>();   // the keys down now: the gamepad key each was sent as, or -1 - target for a stick's direction
    private final KeyMap.Held sticks = new KeyMap.Held();
    private final Set<Integer> devices = new HashSet<>();   // the keyboards that played

    KeyboardPad(Host host) { this.host = host; }

    /** The Controllers page's choice, read again when the game comes back to the screen */
    void load(android.content.Context c) {
        boolean was = on;
        on = PcKeyboard.on(c);
        map = PcKeyboard.map(c);
        if (was && !on) { release(); host.gone(); }
    }

    /** A key event: true when it is the keyboard's and was sent on. typing: a text field has the focus, so a new press is its; menu: a menu has the controller */
    boolean key(KeyEvent e, boolean typing, boolean menu, Runnable back) {
        int k = !on || map == null ? 0 : PcKeyboard.key(e);
        if (k == 0) return false;
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        if (!down && e.getAction() != KeyEvent.ACTION_UP) return false;
        if (k == KeyMap.ESC) { if (down && e.getRepeatCount() == 0) back.run(); return true; }
        Integer was = held.get(k);
        if (!down) {
            if (was == null) return false;
            held.remove(k);
            send(was, false, e);
            return true;
        }
        if (was == null) {
            if (typing || e.isMetaPressed()) return false;
            int t = map.target(k), code = menu ? menuKey(k) : 0;
            if (code == 0 && t < 0) return false;
            was = code != 0 ? code : KeyMap.code(t) != 0 ? KeyMap.code(t) : -1 - t;
            held.put(k, was);
            devices.add(e.getDeviceId());
        }
        send(was, true, e);
        return true;
    }

    private static int menuKey(int k) {
        return k == KeyMap.UP ? KeyEvent.KEYCODE_DPAD_UP : k == KeyMap.DOWN ? KeyEvent.KEYCODE_DPAD_DOWN : k == KeyMap.LEFT ? KeyEvent.KEYCODE_DPAD_LEFT
                : k == KeyMap.RIGHT ? KeyEvent.KEYCODE_DPAD_RIGHT : k == KeyMap.ENTER ? KeyEvent.KEYCODE_BUTTON_A : 0;
    }

    private void send(int what, boolean down, KeyEvent e) { send(what, down, e.getDownTime(), e.getEventTime(), down ? e.getRepeatCount() : 0); }

    private void send(int what, boolean down, long downAt, long at, int repeat) {
        if (what >= 0) { host.key(new KeyEvent(downAt, at, down ? KeyEvent.ACTION_DOWN : KeyEvent.ACTION_UP, what, repeat, 0, ID, 0, 0, InputDevice.SOURCE_GAMEPAD)); return; }
        if (!sticks.set(-1 - what, down)) return;   // the key repeats: the stick has not moved
        MotionEvent.PointerProperties[] pp = {new MotionEvent.PointerProperties()};
        MotionEvent.PointerCoords[] pc = {new MotionEvent.PointerCoords()};
        float[] v = sticks.sticks();
        for (int i = 0; i < v.length; i++) pc[0].setAxisValue(Xbox360Report.AXES[i], v[i]);   // X, Y, Z, RZ; its triggers and hat stay at rest
        MotionEvent m = MotionEvent.obtain(at, at, MotionEvent.ACTION_MOVE, 1, pp, pc, 0, 0, 1, 1, ID, 0, InputDevice.SOURCE_JOYSTICK, 0);
        host.motion(m);
        m.recycle();
    }

    /** Every key let go: the window lost the focus, and their releases go elsewhere */
    void release() {
        if (held.isEmpty()) return;
        long t = android.os.SystemClock.uptimeMillis();
        Integer[] what = held.values().toArray(new Integer[0]);
        held.clear();
        for (int w : what) send(w, false, t, t, 0);
    }

    /** An input device is gone: with the last keyboard that played, its player is free */
    void removed(int device) { if (devices.remove(device) && devices.isEmpty()) { release(); host.gone(); } }
}
