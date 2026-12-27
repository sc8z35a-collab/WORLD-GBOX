package app.worldgbox;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.app.GameManager;
import android.app.GameState;
import android.app.NotificationManager;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Insets;
import android.graphics.PixelFormat;
import android.media.AudioManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.VibrationAttributes;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.provider.Settings;
import android.text.InputFilter;
import android.text.InputType;
import android.view.Display;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.window.OnBackInvokedDispatcher;
import android.window.SplashScreenView;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/** 画面。絵は全部 C++ が描く。ここは、指・切り欠き・戻る・文字入れ・書類選びなど、スマホとのつなぎだけ。 */
public final class MainActivity extends Activity implements SurfaceHolder.Callback, Native.Screen {
    private static final int PICK_SAVE = 1, PICK_OPEN = 2, ASK_NOTE = 3;

    private Canvas canvas;
    private Ears ears;
    private SplashScreenView splash;
    private boolean ready, brief, opened;                                // ready: 1 枚目の絵が出た / brief: 書類選びなど、すぐ戻る用事 / opened: 前に出ている
    private String shareFrom;
    private int fps = 120, w, h;

    /** 指の動きを、間引かずにそのまま渡す面 */
    private static final class Canvas extends SurfaceView {
        Canvas(Context c) { super(c); setFocusable(true); setFocusableInTouchMode(true); setKeepScreenOn(true); }

        @Override public boolean onTouchEvent(MotionEvent e) {
            final int a = e.getActionMasked(), k = e.getActionIndex();
            switch (a) {
                case MotionEvent.ACTION_DOWN: case MotionEvent.ACTION_POINTER_DOWN: if (a == MotionEvent.ACTION_DOWN) requestUnbufferedDispatch(e); Native.touch(Native.DOWN, e.getPointerId(k), e.getX(k), e.getY(k)); return true;
                case MotionEvent.ACTION_MOVE: for (int i = 0; i < e.getPointerCount(); i++) Native.touch(Native.MOVE, e.getPointerId(i), e.getX(i), e.getY(i)); return true;
                case MotionEvent.ACTION_UP: case MotionEvent.ACTION_POINTER_UP: Native.touch(Native.UP, e.getPointerId(k), e.getX(k), e.getY(k)); if (a == MotionEvent.ACTION_UP) performClick(); return true;
                case MotionEvent.ACTION_CANCEL: Native.cancel(); return true;
                default: return super.onTouchEvent(e);
            }
        }
        @Override public boolean performClick() { return super.performClick(); }
    }

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        Native.screen = this;
        final WindowManager.LayoutParams p = getWindow().getAttributes();
        p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
        getWindow().setAttributes(p);
        getSplashScreen().setOnExitAnimationListener(v -> { if (ready) v.remove(); else splash = v; });   // 1 枚目の絵ができるまで、起動の絵を残す

        Home.start(this, false);
        ears = new Ears(this);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);                // 音量ボタンは、いつもゲームの音を変える
        final FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(getColor(R.color.night));
        canvas = new Canvas(this);
        canvas.getHolder().setFormat(PixelFormat.RGBA_8888);
        canvas.getHolder().addCallback(this);
        root.addView(canvas, new FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
        setContentView(root);
        canvas.setOnApplyWindowInsetsListener((v, i) -> { layout(i); return WindowInsets.CONSUMED; });
        getOnBackInvokedDispatcher().registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, Native::back);
        full();
        speed();
    }

    @Override protected void onStart() {
        super.onStart();
        Native.screen = this;
        opened = true;
        WorldService.end(this);
        WorldService.battery(this);
        Native.enter();
        ears.open();
    }

    @Override protected void onResume() { super.onResume(); brief = false; }   // 書類選びなどから戻った

    @Override protected void onStop() {
        opened = false;
        ears.close();
        final boolean quick = brief && !isFinishing();
        brief = false;
        if (Native.leave(quick)) WorldService.begin(this);               // 世界はこのまま進む。見守るサービスを始める
        super.onStop();
    }

    @Override protected void onDestroy() {
        if (Native.screen == this) Native.screen = null;
        super.onDestroy();
    }

    @Override public void onWindowFocusChanged(boolean has) { super.onWindowFocusChanged(has); if (has) full(); else Native.cancel(); }
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        if (e.getAction() == KeyEvent.ACTION_DOWN && (e.getKeyCode() == KeyEvent.KEYCODE_VOLUME_UP || e.getKeyCode() == KeyEvent.KEYCODE_VOLUME_DOWN)) ears.back();
        return super.dispatchKeyEvent(e);
    }
    @Override public void onTrimMemory(int level) { super.onTrimMemory(level); if (level >= TRIM_MEMORY_BACKGROUND) Native.trim(); }

    // ---- 面
    @Override public void surfaceCreated(SurfaceHolder s) {}
    @Override public void surfaceChanged(SurfaceHolder s, int format, int ww, int hh) {
        w = ww; h = hh;
        final WindowInsets i = canvas.getRootWindowInsets();
        if (i != null) layout(i); else Native.layout(w, h, getResources().getDisplayMetrics().density, 0, 0, 0, 0);
        Native.surface(s.getSurface(), ww, hh);
    }
    @Override public void surfaceDestroyed(SurfaceHolder s) { Native.surfaceGone(); }

    /** 全画面。帯は、はしから引いたときだけ出る */
    private void full() {
        final WindowInsetsController c = getWindow().getInsetsController();
        if (c == null) return;
        c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        c.hide(WindowInsets.Type.systemBars());
    }

    /** 切り欠きと、下からの操作の帯をよける */
    private void layout(WindowInsets i) {
        if (w <= 0 || h <= 0) return;
        final float dp = getResources().getDisplayMetrics().density;
        final Insets cut = i.getInsetsIgnoringVisibility(WindowInsets.Type.displayCutout()), g = i.getInsetsIgnoringVisibility(WindowInsets.Type.mandatorySystemGestures());
        final int most = Math.round(28 * dp);
        Native.layout(w, h, dp, cut.left, cut.top, cut.right, Math.max(cut.bottom, Math.min(g.bottom, most)));
    }

    /** 決めた枚数に合う、画面の光り方を選ぶ (同じ大きさの中で) */
    private void speed() {
        final Display d = getDisplay();
        if (d == null) return;
        final Display.Mode now = d.getMode();
        Display.Mode best = null;
        for (Display.Mode m : d.getSupportedModes()) {
            if (m.getPhysicalWidth() != now.getPhysicalWidth() || m.getPhysicalHeight() != now.getPhysicalHeight()) continue;
            final float r = m.getRefreshRate(), b = best == null ? 0 : best.getRefreshRate();
            if (best == null || (b < fps - 1 ? r > b : r >= fps - 1 && r < b)) best = m;   // 足りる中で一番低い物。足りる物がなければ一番高い物
        }
        final WindowManager.LayoutParams p = getWindow().getAttributes();
        if (best != null && p.preferredDisplayModeId != best.getModeId()) { p.preferredDisplayModeId = best.getModeId(); getWindow().setAttributes(p); }
    }

    // ---- C++ から頼まれる用事
    @Override public void on(int what, int n, String a, String b) {
        switch (what) {
            case Native.ASK: ask(a, b, n); break;
            case Native.BUZZ: buzz(n); break;
            case Native.PHONE: phone(n); break;
            case Native.LEAVE: moveTaskToBack(true); break;
            case Native.SHARE: share(a, b); break;
            case Native.BRING: pick(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PICK_OPEN); break;
            case Native.COPY: getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText(getString(R.string.app_name), a)); break;
            case Native.RATE: fps = n; speed(); break;
            case Native.READY: ready = true; if (splash != null) { final SplashScreenView v = splash; splash = null; v.animate().alpha(0).setDuration(220).withEndAction(v::remove).start(); } break;
            case Native.FAIL: new AlertDialog.Builder(this).setTitle(R.string.fail).setMessage(a).setPositiveButton(R.string.close, (d, i) -> finish()).setCancelable(false).show(); break;
            case Native.LOADING: game(n != 0); break;
            default: break;
        }
    }

    /** 読みこみ中かどうかを伝える。読みこみの間だけ、スマホが速く動いてくれる */
    private void game(boolean loading) {
        final GameManager g = getSystemService(GameManager.class);
        if (g != null) g.setGameState(new GameState(loading, loading ? GameState.MODE_NONE : GameState.MODE_GAMEPLAY_INTERRUPTIBLE));
    }

    private void ask(String title, String text, int max) {
        final EditText t = new EditText(this);
        t.setSingleLine(true);
        t.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        t.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_FULLSCREEN);
        if (max > 0) t.setFilters(new InputFilter[] {new InputFilter.LengthFilter(max)});
        t.setText(text);
        t.selectAll();
        final FrameLayout box = new FrameLayout(this);
        final int m = Math.round(22 * getResources().getDisplayMetrics().density);
        box.setPadding(m, m / 2, m, 0);
        box.addView(t);
        final boolean[] done = {false};
        final AlertDialog d = new AlertDialog.Builder(this).setTitle(title).setView(box)
                .setPositiveButton(R.string.ok, (x, i) -> { done[0] = true; Native.answer(true, t.getText().toString().trim()); })
                .setNegativeButton(R.string.cancel, null).create();
        d.setOnDismissListener(x -> { if (!done[0]) Native.answer(false, ""); full(); });
        t.setOnEditorActionListener((v, id, e) -> { if (id != EditorInfo.IME_ACTION_DONE) return false; d.getButton(AlertDialog.BUTTON_POSITIVE).performClick(); return true; });
        if (d.getWindow() != null) d.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        d.show();
        t.requestFocus();
    }

    private void buzz(int k) {
        final Vibrator v = getSystemService(Vibrator.class);
        if (v == null || !v.hasVibrator()) return;
        final VibrationEffect e = VibrationEffect.createPredefined(k <= 0 ? VibrationEffect.EFFECT_TICK : (k == 1 ? VibrationEffect.EFFECT_CLICK : VibrationEffect.EFFECT_HEAVY_CLICK));
        v.vibrate(e, VibrationAttributes.createForUsage(k >= 2 ? VibrationAttributes.USAGE_MEDIA : VibrationAttributes.USAGE_TOUCH));
    }

    // ---- 画面を閉じても進めるための、スマホの設定を開く。機種の専用の画面がなければ、アプリの情報の画面へ
    private void phone(int k) {
        final Intent info = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", getPackageName(), null));
        switch (k) {
            case 0: go(new Intent().setComponent(new ComponentName("com.miui.powerkeeper", "com.miui.powerkeeper.ui.HiddenAppsConfigActivity")).putExtra("package_name", getPackageName()).putExtra("package_label", getString(R.string.app_name)), new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS), info); break;
            case 1: go(new Intent().setComponent(new ComponentName("com.miui.securitycenter", "com.miui.permcenter.autostart.AutoStartManagementActivity")), info); break;
            case 3:
                if (checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED && (shouldShowRequestPermissionRationale(Manifest.permission.POST_NOTIFICATIONS) || !Home.prefs(this).getBoolean("asked", false))) {
                    Home.prefs(this).edit().putBoolean("asked", true).apply();
                    requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, ASK_NOTE);
                } else if (getSystemService(NotificationManager.class).areNotificationsEnabled()) Native.say(getString(R.string.note_ok), true);
                else go(new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, getPackageName()), info);
                break;
            default: go(info); break;
        }
    }
    private void go(Intent... list) {
        for (Intent i : list) try { brief = true; startActivity(i); return; } catch (ActivityNotFoundException | SecurityException e) { brief = false; }
        Native.say(getString(R.string.no_page), false);
    }
    @Override public void onRequestPermissionsResult(int code, String[] names, int[] got) {
        super.onRequestPermissionsResult(code, names, got);
        if (code == ASK_NOTE && got.length > 0) Native.say(getString(got[0] == PackageManager.PERMISSION_GRANTED ? R.string.note_ok : R.string.note_no), got[0] == PackageManager.PERMISSION_GRANTED);
    }

    // ---- セーブを外へ書き出す / 外から取りこむ
    private void share(String path, String name) {
        shareFrom = path;
        pick(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/octet-stream").putExtra(Intent.EXTRA_TITLE, name), PICK_SAVE);
    }
    private void pick(Intent i, int code) {
        try { brief = true; startActivityForResult(i, code); } catch (ActivityNotFoundException e) { brief = false; Native.say(getString(R.string.no_page), false); }
    }
    @Override protected void onActivityResult(int code, int result, Intent data) {
        super.onActivityResult(code, result, data);
        final Uri u = data == null ? null : data.getData();
        if (result != RESULT_OK || u == null) return;
        final String from = shareFrom;
        final File to = new File(getCacheDir(), "bring_" + System.currentTimeMillis() + ".gbs");
        new Thread(() -> {                                               // 大きいファイルなので、裏で写す
            if (code == PICK_OPEN) { final File[] old = getCacheDir().listFiles((d, n) -> n.startsWith("bring_")); if (old != null) for (File f : old) f.delete(); }   // 前に取りこんだ物の残り
            if (code == PICK_SAVE && from != null) {
                try (InputStream in = new FileInputStream(from); OutputStream out = getContentResolver().openOutputStream(u, "wt")) { in.transferTo(out); Native.say(getString(R.string.shared), true); }
                catch (IOException | RuntimeException e) { Native.say(getString(R.string.share_no), false); }
            } else if (code == PICK_OPEN) {
                try (InputStream in = getContentResolver().openInputStream(u); OutputStream out = new FileOutputStream(to)) { in.transferTo(out); }
                catch (IOException | RuntimeException e) { Native.say(getString(R.string.bring_no), false); return; }
                Native.brought(to.getAbsolutePath());
            }
        }, "gbox-file").start();
    }
}
