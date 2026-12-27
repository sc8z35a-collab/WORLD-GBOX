package app.worldgbox;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioAttributes;
import android.media.AudioDeviceCallback;
import android.media.AudioDeviceInfo;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.AudioPlaybackConfiguration;
import android.os.Handler;
import android.os.Looper;

import java.util.List;

/**
 * 音の順番待ち。画面が前に出ている間だけ働く。
 *   ほかのアプリの音楽が鳴っているとき = 音楽だけ休み、効果音は鳴らす
 *   電話や案内の声の間 = 全部止める。終わったら戻す
 *   イヤホンが抜けたとき = 全部止める。つなぎ直すか、音量ボタンを押すと戻す
 */
final class Ears {
    private final Context c;
    private final AudioManager am;
    private final AudioFocusRequest ask;
    private final Handler h = new Handler(Looper.getMainLooper());
    private boolean on, mine, others, call, pulled;                      // on: 前に出ている / mine: 順番をもらっている / others: ほかの音楽 / call: 電話など / pulled: イヤホンが抜けた

    private final BroadcastReceiver noisy = new BroadcastReceiver() {
        @Override public void onReceive(Context x, Intent i) { if (!pulled) { pulled = true; tell(4); } }
    };
    private final AudioManager.AudioPlaybackCallback plays = new AudioManager.AudioPlaybackCallback() {
        @Override public void onPlaybackConfigChanged(List<AudioPlaybackConfiguration> l) {
            final boolean now = music(l);
            if (now == others) return;
            others = now;
            if (!others && !mine) take();                                // ほかの音楽が終わった。こちらの番
            tell(0);
        }
    };
    private final AudioDeviceCallback parts = new AudioDeviceCallback() {
        @Override public void onAudioDevicesAdded(AudioDeviceInfo[] l) { if (pulled) for (AudioDeviceInfo d : l) if (d.isSink() && phones(d.getType())) { back(); return; } }
    };

    Ears(Context x) {
        c = x;
        am = x.getSystemService(AudioManager.class);
        ask = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
                .setAcceptsDelayedFocusGain(true).setOnAudioFocusChangeListener(this::turn, h).build();
    }

    void open() {
        if (on || am == null) return;
        on = true;
        pulled = false;
        call = false;
        others = music(am.getActivePlaybackConfigurations());
        if (!others) take();
        c.registerReceiver(noisy, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY), Context.RECEIVER_NOT_EXPORTED);
        am.registerAudioPlaybackCallback(plays, h);
        am.registerAudioDeviceCallback(parts, h);
        tell(0);
    }

    void close() {
        if (!on) return;
        on = false;
        c.unregisterReceiver(noisy);
        am.unregisterAudioPlaybackCallback(plays);
        am.unregisterAudioDeviceCallback(parts);
        am.abandonAudioFocusRequest(ask);
        mine = false;
    }

    /** 音量ボタンが押された・イヤホンがつながった: また鳴らしてよい */
    void back() { if (pulled) { pulled = false; tell(0); } }

    private void take() {
        final int r = am.requestAudioFocus(ask);
        mine = r == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        call = !mine;                                                    // 電話の途中など。終わると turn() に知らせが来る
    }

    private void turn(int f) {
        if (!on) return;
        switch (f) {
            case AudioManager.AUDIOFOCUS_GAIN: mine = true; call = false; break;
            case AudioManager.AUDIOFOCUS_LOSS: mine = false; call = false; others = music(am.getActivePlaybackConfigurations()); break;
            case AudioManager.AUDIOFOCUS_LOSS_TRANSIENT: call = true; break;
            default: return;                                             // 少し小さくする分は、スマホがやってくれる
        }
        tell(0);
    }

    private void tell(int why) { Native.ears((call || pulled ? 0 : 1) | (others ? 0 : 2) | why); }

    private static boolean music(List<AudioPlaybackConfiguration> l) {   // こちらの音は USAGE_GAME なので、混ざらない
        for (AudioPlaybackConfiguration p : l) if (p.getAudioAttributes().getUsage() == AudioAttributes.USAGE_MEDIA) return true;
        return false;
    }
    private static boolean phones(int t) {
        switch (t) {
            case AudioDeviceInfo.TYPE_WIRED_HEADSET: case AudioDeviceInfo.TYPE_WIRED_HEADPHONES: case AudioDeviceInfo.TYPE_USB_HEADSET: case AudioDeviceInfo.TYPE_BLUETOOTH_A2DP: case AudioDeviceInfo.TYPE_BLE_HEADSET: case AudioDeviceInfo.TYPE_HEARING_AID: return true;
            default: return false;
        }
    }
}
