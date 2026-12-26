package dev.peanuts.ui;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;

/** Cashew mark with a progress ring. Coordinates use the launcher vector's 108-unit canvas. */
final class PeanutArt {
    private final Path nut = new Path(), highlight = new Path();
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);

    PeanutArt() {
        nut.moveTo(70,20);
        nut.cubicTo(86,30,90,55,76,73);
        nut.cubicTo(64,89,42,93,30,83);
        nut.cubicTo(21,75,25,63,36,62);
        nut.cubicTo(49,61,56,54,55,43);
        nut.cubicTo(54,33,50,28,53,22);
        nut.cubicTo(56,16,64,16,70,20);
        nut.close();
        highlight.moveTo(70,31);
        highlight.cubicTo(77,43,76,57,67,67);
        highlight.cubicTo(59,76,47,79,39,76);
        paint.setStrokeCap(Paint.Cap.ROUND);
    }

    /** The nut's outline in its 108 units (CashewFrame's window) */
    Path shell() { return new Path(nut); }

    void draw(Canvas c, float progress, float swing, float deg, int alpha) {
        draw(c, progress, swing, deg, alpha, 0, 0, 0);
    }

    void draw(Canvas c, float progress, float swing, float deg, int alpha, float fade, float top, float bottom) {
        int opacity = Math.max(0, Math.min(255, Math.round(alpha * (1 - fade))));
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(3);
        paint.setColor(0xFF4FDDB8);
        paint.setAlpha(opacity / 5);
        c.drawCircle(54,54,49,paint);
        paint.setAlpha(opacity);
        c.drawArc(5,5,103,103,-90,360 * Math.min(1, Math.max(0, progress)),false,paint);
        c.save();
        c.rotate(deg * 0.35f,54,54);
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(0xFFFFC65C);
        paint.setAlpha(opacity);
        c.drawPath(nut,paint);
        paint.setStyle(Paint.Style.STROKE);
        paint.setColor(0xFF482909);
        paint.setAlpha(opacity / 2);
        c.drawPath(highlight,paint);
        c.restore();
    }
}
