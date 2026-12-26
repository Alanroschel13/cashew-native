package dev.peanuts.ui;

import dev.peanuts.app.PeanutBackgroundView;
import dev.peanuts.app.R;
import dev.peanuts.app.Say;

import android.app.Activity;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.view.Gravity;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
import java.util.Locale;

/**
 * The screen over the game while its shaders are prepared before it starts (GameActivity.prewarmTick: the startup prewarm's pipelines, then the shader
 * parts of the game's programs, vka_pso.c pp_prepare; minutes for a large game, once per GPU driver). The game's cover seen through the cashew's outline
 * (CashewFrame, on PeanutArt's shell), whose edge fills as the count goes up, beside the percentage, the count and the two ways out.
 */
public final class PrepareCover extends FrameLayout {
    private final CashewFrame frame;
    private final TextView percent, count;
    private final PeanutBackgroundView back;

    private boolean skipped, closed;

    /** driver: the GPU driver's name as the settings show it, null for the system's; playAnyway: the step stops and the game starts; close: the game is left */
    public PrepareCover(Activity a, String titleId, String name, String driver, Runnable playAnyway, Runnable close) {
        super(a);
        setClickable(true);   // nothing under it takes a touch
        setBackgroundColor(PUi.col(a, R.color.pn_bg));
        back = new PeanutBackgroundView(a);
        addView(back, new LayoutParams(-1, -1));
        back.setRunning(true);

        boolean wide = a.getResources().getConfiguration().screenWidthDp >= 600;
        LinearLayout page = new LinearLayout(a);
        page.setOrientation(wide ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        int pad = PUi.dp(a, wide ? 48 : 28);
        page.setPadding(pad, PUi.dp(a, 24), pad, PUi.dp(a, 24));

        // The cover through the cashew's outline; the line round it is the progress
        frame = new CashewFrame(a);
        frame.art(cover(a, titleId));
        frame.progress(0f);

        LinearLayout col = new LinearLayout(a);
        col.setOrientation(LinearLayout.VERTICAL);
        percent = PUi.text(a, "0%", 64, R.color.pn_text, 800);
        percent.setLetterSpacing(-0.04f);
        percent.setIncludeFontPadding(false);
        percent.setFontFeatureSettings("tnum");
        col.addView(percent);
        boolean named = name != null && !name.isEmpty() && !"null".equals(name);
        TextView title = PUi.text(a, named ? Say.t("Preparing ", "Preparando ") + name : Say.t("Preparing the game", "Preparando o jogo"), 20, R.color.pn_text, 700);
        title.setMaxLines(2);
        PUi.add(col, title, 10);
        count = PUi.text(a, Say.t("Counting the shaders", "Contando os shaders"), 15, R.color.pn_accent, 600);
        PUi.add(col, count, 4);
        String gpu = driver == null ? Say.t("the system's graphics driver", "o driver gráfico do sistema") : Say.t("the graphics driver ", "o driver gráfico ") + driver;
        TextView once = PUi.text(a, Say.t("This happens once for ", "Isso acontece uma vez para ") + gpu + Say.t(". The next start is immediate.", ". Na próxima vez o jogo abre direto."), 14, R.color.pn_text_2, 400);
        PUi.add(col, once, 12);

        // Play now (what is prepared so far is kept, the rest at the next start) and Leave
        LinearLayout actions = PUi.row(a);
        final Button[] play = new Button[1];
        play[0] = PUi.button(a, Say.t("Play now", "Jogar agora"), PUi.Kind.TONAL, v -> {
            if (skipped) return;
            skipped = true;
            play[0].setAlpha(0.4f);
            count.setText(Say.t("Finishing the shader in progress, then the game starts", "Terminando o shader atual, depois o jogo abre"));   // (a large one can take most of a minute)
            playAnyway.run();
        });
        play[0].setContentDescription(Say.t("Play now: start the game and prepare the rest next time", "Jogar agora: abre o jogo e prepara o resto na próxima vez"));
        actions.addView(play[0], PUi.wrap());
        Button shut = PUi.button(a, Say.t("Leave", "Sair"), PUi.Kind.QUIET, v -> { if (closed) return; closed = true; close.run(); });
        shut.setContentDescription(Say.t("Leave the game. Shaders prepared up to the last half minute are kept", "Sair do jogo. Os shaders prontos até o último meio minuto ficam guardados"));
        LinearLayout.LayoutParams sp = PUi.wrap();
        sp.leftMargin = PUi.dp(a, 6);
        actions.addView(shut, sp);
        PUi.add(col, actions, 22);

        if (wide) {
            page.addView(col, new LinearLayout.LayoutParams(0, -2, 1.1f));
            LinearLayout.LayoutParams fp = new LinearLayout.LayoutParams(0, -1, 1f);
            fp.leftMargin = PUi.dp(a, 32);
            page.addView(frame, fp);
        } else {
            page.addView(frame, new LinearLayout.LayoutParams(-1, PUi.dp(a, 320)));
            LinearLayout.LayoutParams cp = new LinearLayout.LayoutParams(-1, -2);
            cp.topMargin = PUi.dp(a, 28);
            page.addView(col, cp);
        }
        addView(page, new LayoutParams(-1, -1));
    }

    /** done of total, from the host (Native.prewarmProgress) */
    public void set(int done, int total) {
        if (total <= 0 || skipped) return;
        if (done > total) done = total;
        percent.setText((int) (100L * done / total) + "%");
        count.setText(String.format(Locale.getDefault(), Say.t("%,d of %,d shaders", "%,d de %,d shaders"), done, total));
        frame.progress(done / (float) total);
    }

    @Override protected void onDetachedFromWindow() { back.setRunning(false); super.onDetachedFromWindow(); }

    private static Bitmap cover(Context c, String titleId) {
        if (titleId == null || titleId.isEmpty() || "null".equals(titleId)) return null;
        File f = new File(c.getFilesDir(), "icons/" + titleId + ".png");
        if (!f.isFile()) return null;
        // about twice the 176 dp it is shown at: a full-size icon is not decoded whole
        int target = Math.round(352 * c.getResources().getDisplayMetrics().density);
        BitmapFactory.Options b = new BitmapFactory.Options(); b.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(f.getPath(), b);
        BitmapFactory.Options o = new BitmapFactory.Options(); o.inSampleSize = 1;
        while (o.inSampleSize < 16 && b.outWidth / (o.inSampleSize * 2) >= target && b.outHeight / (o.inSampleSize * 2) >= target) o.inSampleSize *= 2;
        return BitmapFactory.decodeFile(f.getPath(), o);
    }
}
