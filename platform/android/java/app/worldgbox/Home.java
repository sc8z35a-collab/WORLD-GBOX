package app.worldgbox;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;

import java.lang.reflect.Method;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.List;
import java.util.Locale;

/** 画面とサービスのどちらから始まっても、本体を 1 回だけ起こす。 */
final class Home {
    private static final String RUN = "outside";                         // 画面の外で世界を進めている間だけ true
    private static boolean started;

    static synchronized void start(Context c, boolean outside) {
        if (started) return;
        started = true;
        final Context app = c.getApplicationContext();
        String last = "";
        boolean stopped = false;
        try {
            final List<ApplicationExitInfo> l = app.getSystemService(ActivityManager.class).getHistoricalProcessExitReasons(null, 0, 1);
            if (!l.isEmpty()) {
                final ApplicationExitInfo i = l.get(0);
                stopped = i.getReason() == ApplicationExitInfo.REASON_USER_REQUESTED;
                last = "前の終わり方 " + reason(i.getReason()) + (i.getDescription() == null ? "" : " (" + i.getDescription() + ")") + " " + new SimpleDateFormat("M/d HH:mm", Locale.JAPAN).format(new Date(i.getTimestamp())) + " ・ " + (i.getRss() >> 10) + " MB";
            }
        } catch (RuntimeException e) { last = ""; }
        final String os = prop("ro.mi.os.version.name");
        final String device = Build.MANUFACTURER + " " + Build.MODEL + " (" + Build.SOC_MODEL + ") ・ Android " + Build.VERSION.RELEASE + " (" + Build.VERSION.SDK_INT + ")" + (os.isEmpty() ? "" : " ・ HyperOS " + os) + " ・ 版 " + version(app) + (last.isEmpty() ? "" : "\n" + last);
        Native.start(app.getAssets(), app.getFilesDir().getAbsolutePath(), app.getCacheDir().getAbsolutePath(), device, outside, stopped);
    }

    /** 前は、自分で止めた (通知の一覧の「停止」など) か。そのときは勝手に再開しない */
    static boolean stoppedByUser(Context c) {
        try {
            final List<ApplicationExitInfo> l = c.getSystemService(ActivityManager.class).getHistoricalProcessExitReasons(null, 0, 1);
            return !l.isEmpty() && l.get(0).getReason() == ApplicationExitInfo.REASON_USER_REQUESTED;
        } catch (RuntimeException e) { return false; }
    }
    static boolean wasRunning(Context c) { return prefs(c).getBoolean(RUN, false); }
    static void running(Context c, boolean on) { if (wasRunning(c) != on) prefs(c).edit().putBoolean(RUN, on).commit(); }   // すぐ終わらされても残るよう、その場で書く

    static SharedPreferences prefs(Context c) { return c.getApplicationContext().getSharedPreferences("home", Context.MODE_PRIVATE); }

    static String version(Context c) {
        try { return c.getPackageManager().getPackageInfo(c.getPackageName(), 0).versionName; } catch (Exception e) { return "?"; }
    }

    private static String reason(int r) {
        switch (r) {
            case ApplicationExitInfo.REASON_ANR: return "固まった";
            case ApplicationExitInfo.REASON_CRASH: return "落ちた (Java)";
            case ApplicationExitInfo.REASON_CRASH_NATIVE: return "落ちた (C++)";
            case ApplicationExitInfo.REASON_LOW_MEMORY: return "メモリ不足";
            case ApplicationExitInfo.REASON_USER_REQUESTED: return "自分で止めた";
            case ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE: return "使いすぎで止められた";
            case ApplicationExitInfo.REASON_FREEZER: return "眠っている間に止められた";
            case ApplicationExitInfo.REASON_PACKAGE_UPDATED: return "新しい版に入れかえ";
            case ApplicationExitInfo.REASON_SIGNALED: return "止められた (信号)";
            default: return "その他 " + r;
        }
    }

    /** 機種の細かい名前。読めない機種では空 */
    private static String prop(String key) {
        try {
            final Method m = Class.forName("android.os.SystemProperties").getMethod("get", String.class);
            return String.valueOf(m.invoke(null, key));
        } catch (Exception e) { return ""; }
    }

    private Home() {}
}
