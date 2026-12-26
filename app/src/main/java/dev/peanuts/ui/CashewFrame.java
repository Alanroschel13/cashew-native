package dev.peanuts.ui;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapShader;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PathMeasure;
import android.graphics.RectF;
import android.graphics.Shader;
import android.view.View;

import dev.peanuts.app.R;

/**
 * Cashew's mark as a window: a game's cover seen through the nut's outline (PeanutArt.shell), with a line from coral to mango along its edge. Home's stage shows the
 * whole line; the shader screen draws as much of it as is done ({@link #progress}). Without a cover the nut is filled with the two colours.
 */
final class CashewFrame extends View {
    private final Path unit = wide(new PeanutArt().shell()), shape = new Path(), done = new Path();
    private final RectF box = new RectF();
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG), edge = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final PathMeasure length = new PathMeasure();
    private final Matrix m = new Matrix();
    private Bitmap art;
    private float progress = 1f;

    CashewFrame(Context c) {
        super(c);
        edge.setStyle(Paint.Style.STROKE);
        edge.setStrokeCap(Paint.Cap.ROUND);
        edge.setStrokeWidth(PUi.dp(c, 5));
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    /** The nut a good deal thicker, its bend kept: room for a cover to be recognised */
    private static Path wide(Path nut) {
        Paint p = new Paint();
        p.setStyle(Paint.Style.FILL_AND_STROKE);
        p.setStrokeJoin(Paint.Join.ROUND);
        p.setStrokeWidth(22f);
        Path out = new Path();
        p.getFillPath(nut, out);
        out.op(nut, Path.Op.UNION);
        return out;
    }

    void art(Bitmap b) {
        if (b == art) return;
        art = b;
        fit(getWidth(), getHeight());
        invalidate();
    }

    /** How much of the edge is drawn, 0 to 1 */
    void progress(float p) { progress = Math.max(0f, Math.min(1f, p)); invalidate(); }

    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { fit(w, h); }

    private void fit(int w, int h) {
        if (w <= 0 || h <= 0) return;
        float room = edge.getStrokeWidth();
        unit.computeBounds(box, true);
        float s = Math.min((w - 2 * room) / box.width(), (h - 2 * room) / box.height());
        m.setTranslate(-box.centerX(), -box.centerY());
        m.postScale(s, s);
        m.postTranslate(w / 2f, h / 2f);
        unit.transform(m, shape);
        length.setPath(shape, false);
        shape.computeBounds(box, true);
        int coral = PUi.col(getContext(), R.color.pn_primary), mango = PUi.col(getContext(), R.color.pn_accent);
        edge.setShader(new LinearGradient(box.left, box.bottom, box.right, box.top, coral, mango, Shader.TileMode.CLAMP));
        if (art == null) { fill.setShader(new LinearGradient(box.left, box.bottom, box.right, box.top, coral, mango, Shader.TileMode.CLAMP)); return; }
        BitmapShader b = new BitmapShader(art, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
        float k = Math.max(box.width() / art.getWidth(), box.height() / art.getHeight());
        m.setScale(k, k);
        m.postTranslate(box.centerX() - art.getWidth() * k / 2f, box.centerY() - art.getHeight() * k / 2f);
        b.setLocalMatrix(m);
        fill.setShader(b);
    }

    @Override protected void onDraw(Canvas c) {
        c.drawPath(shape, fill);
        edge.setAlpha(60);
        c.drawPath(shape, edge);
        edge.setAlpha(255);
        if (progress >= 1f) { c.drawPath(shape, edge); return; }
        if (progress <= 0f) return;
        done.rewind();
        length.getSegment(0f, length.getLength() * progress, done, true);
        c.drawPath(done, edge);
    }
}
