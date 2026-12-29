package dev.peanuts.app;

import android.app.Application;
import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.util.Log;

import java.io.IOException;
import java.io.InputStream;

/**
 * The Moto G100 edition (Snapdragon 870, Adreno 650, Android 12): the same app built from the branch moto-g100, its version ending in "-g100". It brings a Turnip driver
 * built from Mesa's source for this phone (scripts/build-turnip.sh), since the phone's own driver is Vulkan 1.1, and updates only from releases of its own kind (UpdateCheck).
 */
final class G100 {
    private G100() {}

    static final String ASSET = "gpu_drivers/turnip-g100.zip";
    /** Raised when the driver in the APK changes: it is then installed again, over the same folder */
    private static final int DRIVER = 1;
    private static final String KEY = "g100_driver";

    static boolean edition() { return UpdateCheck.g100(BuildConfig.VERSION_NAME); }

    /** The APK's driver put in place, before a game or a page reads the drivers. The first time it also becomes the pick, for every game: the one picked before left the
     *  screen black. After that the player's pick stays */
    static void install(Context c) {
        if (!edition() || !Build.SOC_MODEL.toUpperCase(java.util.Locale.ROOT).startsWith("SM8250") || !c.getPackageName().equals(Application.getProcessName())) return;
        SharedPreferences p = Prefs.of(c);
        int had = p.getInt(KEY, 0);
        if (had >= DRIVER) return;
        try (InputStream in = c.getAssets().open(ASSET)) {
            GpuDriver.Info i = GpuDriver.install(c, in, "turnip-g100");
            SharedPreferences.Editor e = p.edit().putInt(KEY, DRIVER);
            if (had == 0) {
                for (String k : p.getAll().keySet()) if (k.startsWith("gpu_driver@")) e.remove(k);
                e.putString("gpu_driver", i.dir.getName());
            }
            e.commit();
        } catch (IOException | RuntimeException e) { Log.w("G100", "the APK's GPU driver was not installed: " + GpuDriver.why(e)); }   // tried again at the next start
    }
}
