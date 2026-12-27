package app.worldgbox;

import android.content.res.AssetManager;
import android.os.Handler;
import android.os.Looper;
import android.view.Surface;

/** C++ の本体への入口。用事は中で列に並ぶので、どこから呼んでもよい。 */
final class Native {
    static { System.loadLibrary("worldgbox"); }

    static final int DOWN = 0, MOVE = 1, UP = 2;

    static native void start(AssetManager assets, String dir, String cache, String device, boolean outside, boolean stopped);
    static native void surface(Surface s, int w, int h);
    static native void surfaceGone();
    static native void layout(int w, int h, float dp, int left, int top, int right, int bottom);
    static native void touch(int kind, int id, float x, float y);
    static native void cancel();
    static native void back();
    /** 画面の外へ。true = 世界はこのまま進む */
    static native boolean leave(boolean brief);
    static native void enter();
    static native void halt();
    static native void battery(int percent, boolean charging);
    static native void answer(boolean ok, String text);
    static native void brought(String path);
    static native void say(String text, boolean ok);
    /** 音: 1 鳴らしてよい, 2 音楽も鳴らしてよい, 4 いまイヤホンが抜けた */
    static native void ears(int bits);
    static native void trim();
    static native void save();
    static native String name();
    static native String line();

    // ---- C++ から頼まれる用事。jni_main.cpp の Up と同じ順番
    static final int ASK = 0, BUZZ = 1, PHONE = 2, LEAVE = 3, SHARE = 4, BRING = 5, COPY = 6, RATE = 7, READY = 8, FAIL = 9, LOADING = 10;

    interface Screen { void on(int what, int n, String a, String b); }

    /** いま開いている画面。なければ null */
    static volatile Screen screen;
    private static final Handler main = new Handler(Looper.getMainLooper());

    static void up(int what, int n, String a, String b) {
        main.post(() -> { final Screen s = screen; if (s != null) s.on(what, n, a, b); });
    }

    private Native() {}
}
