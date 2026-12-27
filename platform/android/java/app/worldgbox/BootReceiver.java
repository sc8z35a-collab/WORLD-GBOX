package app.worldgbox;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;

/** スマホの再起動や、アプリの入れかえの後。画面の外で世界を進めていた途中なら、続きを始める。 */
public final class BootReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context c, Intent i) {
        final String a = i.getAction();
        if (!Intent.ACTION_BOOT_COMPLETED.equals(a) && !Intent.ACTION_MY_PACKAGE_REPLACED.equals(a)) return;
        if (Home.wasRunning(c) && !Home.stoppedByUser(c)) WorldService.begin(c);
    }
}
