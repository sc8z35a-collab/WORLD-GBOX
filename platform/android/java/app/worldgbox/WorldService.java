package app.worldgbox;

import android.app.ForegroundServiceStartNotAllowedException;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.ServiceInfo;
import android.graphics.drawable.Icon;
import android.os.BatteryManager;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;

/** 画面を閉じている間、世界が進むのを見守る。通知に年と人口と出来事、「停止」のボタンを出す。計算は C++ の中で進む。 */
public final class WorldService extends Service {
    static final String STOP = "app.worldgbox.STOP";
    private static final String CHANNEL = "world";
    private static final int ID = 1;

    private final Handler main = new Handler(Looper.getMainLooper());
    private PowerManager.WakeLock awake;
    private String shown = "";
    private long batteryAt;
    private int idle;

    // 「始めて」と頼んでから startForeground を呼ぶまでの間に止めると、Android がアプリを落とす。その間に戻ってきたら、始まった直後に自分で終わる
    private static boolean coming, unwanted;

    /** 画面から離れる瞬間に呼ぶ。始められなかったら false (次に開いたときに追いつく) */
    static boolean begin(Context c) {
        unwanted = false;
        try { c.startForegroundService(new Intent(c, WorldService.class)); coming = true; return true; }
        catch (ForegroundServiceStartNotAllowedException | SecurityException e) { return false; }
    }
    static void end(Context c) {
        Home.running(c, false);
        if (coming) unwanted = true; else c.stopService(new Intent(c, WorldService.class));
    }

    @Override public IBinder onBind(Intent i) { return null; }

    @Override public void onCreate() {
        super.onCreate();
        final NotificationChannel ch = new NotificationChannel(CHANNEL, getString(R.string.channel), NotificationManager.IMPORTANCE_LOW);
        ch.setDescription(getString(R.string.channel_note));
        ch.setShowBadge(false);
        getSystemService(NotificationManager.class).createNotificationChannel(ch);
    }

    @Override public int onStartCommand(Intent i, int flags, int startId) {
        if (i != null && STOP.equals(i.getAction())) { Native.halt(); quit(); return START_NOT_STICKY; }
        try { startForeground(ID, note(getString(R.string.waking)), ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE); }
        catch (ForegroundServiceStartNotAllowedException | SecurityException e) { coming = false; stopSelf(); return START_NOT_STICKY; }
        coming = false;
        if (unwanted) { unwanted = false; quit(); return START_NOT_STICKY; }
        idle = 0;
        Home.running(this, true);
        Home.start(this, true);                                          // スマホの再起動の後などは、画面なしで続きから始める
        if (awake == null) {
            awake = getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "worldgbox:world");
            awake.setReferenceCounted(false);
            awake.acquire();
        }
        main.removeCallbacks(beat);
        main.post(beat);
        return START_STICKY;
    }

    @Override public void onDestroy() {
        main.removeCallbacks(beat);
        if (awake != null && awake.isHeld()) awake.release();
        awake = null;
        super.onDestroy();
    }

    private void quit() {
        Home.running(this, false);
        stopForeground(STOP_FOREGROUND_REMOVE);
        stopSelf();
    }

    private final Runnable beat = new Runnable() {
        @Override public void run() {
            final boolean lit = getSystemService(PowerManager.class).isInteractive();
            final String s = Native.line();
            if (s.isEmpty() && ++idle * (lit ? 5 : 60) >= 90) { quit(); return; }   // 進んでいる世界がないのに、通知だけ残さない
            if (!s.isEmpty()) idle = 0;
            if (!s.isEmpty() && !s.equals(shown)) { shown = s; getSystemService(NotificationManager.class).notify(ID, note(s)); }
            final long now = System.currentTimeMillis();
            if (now - batteryAt > 60_000) { batteryAt = now; battery(WorldService.this); }
            main.postDelayed(this, lit ? 5_000 : 60_000);                // 画面が消えている間は、通知を書きかえる回数を減らす
        }
    };

    static void battery(Context c) {
        final Intent b = c.registerReceiver(null, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
        if (b == null) return;
        final int level = b.getIntExtra(BatteryManager.EXTRA_LEVEL, -1), scale = b.getIntExtra(BatteryManager.EXTRA_SCALE, 100);
        if (level >= 0 && scale > 0) Native.battery(level * 100 / scale, b.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) != 0);
    }

    private Notification note(String text) {
        final PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_SINGLE_TOP), PendingIntent.FLAG_IMMUTABLE);
        final PendingIntent stop = PendingIntent.getService(this, 1, new Intent(this, WorldService.class).setAction(STOP), PendingIntent.FLAG_IMMUTABLE);
        final String name = Native.name();
        return new Notification.Builder(this, CHANNEL)
                .setSmallIcon(R.drawable.ic_note)
                .setColor(0xfff2b544)
                .setContentTitle(name.isEmpty() ? getString(R.string.going) : getString(R.string.going_name, name))
                .setContentText(text)
                .setStyle(new Notification.BigTextStyle().bigText(text))
                .setContentIntent(open)
                .setCategory(Notification.CATEGORY_SERVICE)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .setShowWhen(false)
                .setForegroundServiceBehavior(Notification.FOREGROUND_SERVICE_IMMEDIATE)
                .addAction(new Notification.Action.Builder(Icon.createWithResource(this, R.drawable.ic_note), getString(R.string.stop), stop).build())
                .build();
    }
}
