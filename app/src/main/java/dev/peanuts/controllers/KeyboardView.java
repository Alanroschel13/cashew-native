package dev.peanuts.controllers;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.View;

import dev.peanuts.app.R;
import dev.peanuts.ui.PUi;

import java.util.HashSet;
import java.util.Set;

/** The Controllers page's keyboard: every key in its place, the ones that play in the accent colour with what they are under their name; a key held lights up */
final class KeyboardView extends View {
    // scan code, width in keys; 0: a gap. The rows of a keyboard with a key between Shift and Z (ISO, ABNT2) and of a US one
    private static final float[][] ISO = {
            {41, 1, 2, 1, 3, 1, 4, 1, 5, 1, 6, 1, 7, 1, 8, 1, 9, 1, 10, 1, 11, 1, 12, 1, 13, 1, 14, 2},
            {15, 1.5f, 16, 1, 17, 1, 18, 1, 19, 1, 20, 1, 21, 1, 22, 1, 23, 1, 24, 1, 25, 1, 26, 1, 27, 1},
            {58, 1.75f, 30, 1, 31, 1, 32, 1, 33, 1, 34, 1, 35, 1, 36, 1, 37, 1, 38, 1, 39, 1, 40, 1, 43, 1, 28, 1.25f},
            {42, 1.25f, 86, 1, 44, 1, 45, 1, 46, 1, 47, 1, 48, 1, 49, 1, 50, 1, 51, 1, 52, 1, 53, 1, 89, 1, 54, 1.75f, 0, 1.25f, 103, 1},
            {29, 1.5f, 0, 1.25f, 56, 1.25f, 57, 6, 100, 1.25f, 0, 2.25f, 97, 1.5f, 0, .25f, 105, 1, 108, 1, 106, 1}};
    private static final float[][] US = {ISO[0],
            {15, 1.5f, 16, 1, 17, 1, 18, 1, 19, 1, 20, 1, 21, 1, 22, 1, 23, 1, 24, 1, 25, 1, 26, 1, 27, 1, 43, 1.5f},
            {58, 1.75f, 30, 1, 31, 1, 32, 1, 33, 1, 34, 1, 35, 1, 36, 1, 37, 1, 38, 1, 39, 1, 40, 1, 28, 2.25f},
            {42, 2.25f, 44, 1, 45, 1, 46, 1, 47, 1, 48, 1, 49, 1, 50, 1, 51, 1, 52, 1, 53, 1, 54, 2.75f, 0, 1.25f, 103, 1}, ISO[4]};
    private static final float WIDE = 18.25f, TALL = 1.25f;   // in key widths

    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF box = new RectF();
    private final Set<Integer> held = new HashSet<>();
    private final boolean brazil;
    private KeyMap map;
    private int waiting = -1;   // the target that waits for a key

    KeyboardView(Context c, KeyMap m, boolean brazil) { super(c); map = m; this.brazil = brazil; setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO); }   // the list says the same

    void show(KeyMap m, int target) { map = m; waiting = target; invalidate(); }
    void press(int key, boolean down) { if (down ? held.add(key) : held.remove(key)) invalidate(); }

    @Override protected void onMeasure(int w, int h) {
        int width = MeasureSpec.getSize(w);
        setMeasuredDimension(width, Math.round(width / WIDE * TALL * ISO.length));
    }

    @Override public void onWindowFocusChanged(boolean has) { super.onWindowFocusChanged(has); if (!has) { held.clear(); invalidate(); } }

    @Override protected void onDraw(Canvas c) {
        float u = getWidth() / WIDE, h = u * TALL, gap = u * .06f, y = 0;
        paint.setTextAlign(Paint.Align.CENTER);
        for (float[] row : brazil ? ISO : US) {
            float x = 0;
            for (int i = 0; i < row.length; i += 2) {
                int k = (int) row[i];
                float w = row[i + 1] * u;
                if (k != 0) key(c, k, x + gap, y + gap, x + w - gap, y + h - gap, u);
                x += w;
            }
            y += h;
        }
    }

    private void key(Canvas c, int k, float l, float t, float r, float b, float u) {
        int target = map.target(k);
        boolean down = held.contains(k), plays = target >= 0, asked = plays && target == waiting;
        box.set(l, t, r, b);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(PUi.col(getContext(), down ? R.color.pn_text : plays ? R.color.pn_primary : R.color.pn_tint));
        c.drawRoundRect(box, u * .16f, u * .16f, paint);
        if (asked) {
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(u * .1f);
            paint.setColor(PUi.col(getContext(), R.color.pn_text));
            c.drawRoundRect(box, u * .16f, u * .16f, paint);
            paint.setStyle(Paint.Style.FILL);
        }
        paint.setColor(PUi.col(getContext(), down ? R.color.pn_bg : plays ? R.color.pn_on_primary : R.color.pn_text_2));
        String name = KeyMap.label(k, brazil);
        float mid = (l + r) / 2, room = r - l - u * .12f;
        if (!plays) { text(c, name, mid, (t + b) / 2 + u * .13f, u * .36f, room, false); return; }
        text(c, name, mid, t + u * .42f, u * .34f, room, false);
        text(c, KeyMap.mark(target), mid, b - u * .16f, u * .5f, room, true);
    }

    private void text(Canvas c, String s, float x, float y, float size, float room, boolean bold) {
        paint.setFakeBoldText(bold);
        paint.setTextSize(size);
        float w = paint.measureText(s);
        if (w > room) paint.setTextSize(size * room / w);
        c.drawText(s, x, y, paint);
    }
}
