package com.example.pokerranking;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.PixelFormat;
import android.os.Build;
import android.os.IBinder;
import android.provider.Settings;
import android.util.DisplayMetrics;
import android.view.Gravity;
import android.view.WindowManager;

/** Servicio en primer plano que aloja el panel flotante por encima de otras aplicaciones. */
public class OverlayService extends Service {
    static final String ACTION_SHOW = "com.example.pokerranking.SHOW";
    private static final String CHANNEL = "panel";
    private static final int NOTIF_ID = 1;

    private WindowManager wm;
    private PanelView view;
    private WindowManager.LayoutParams lp;

    @Override
    public IBinder onBind(Intent i) { return null; }

    @Override
    public void onCreate() {
        super.onCreate();
        startAsForeground();
        if (!Settings.canDrawOverlays(this)) { stopSelf(); return; }

        wm = (WindowManager) getSystemService(WINDOW_SERVICE);
        view = new PanelView(this, this);
        initScreen();

        lp = new WindowManager.LayoutParams(
                1, 1, WindowManager.LayoutParams.TYPE_APPLICATION_OVERLAY,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
                        | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS
                        | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
                PixelFormat.TRANSLUCENT);
        lp.gravity = Gravity.TOP | Gravity.START;
        applyLayout();
        wm.addView(view, lp);
    }

    private void initScreen() {
        DisplayMetrics m = new DisplayMetrics();
        wm.getDefaultDisplay().getRealMetrics(m);
        PanelView.nInit(m.widthPixels, m.heightPixels, m.density);
    }

    private void applyLayout() {
        int[] l = PanelView.nLayout();
        lp.x = l[0]; lp.y = l[1]; lp.width = l[2]; lp.height = l[3];
    }

    /** Llamado tras cada toque: mueve / redimensiona la ventana del sistema. */
    void relayout() {
        if (view == null) return;
        int[] l = PanelView.nLayout();
        if (l[0] != lp.x || l[1] != lp.y || l[2] != lp.width || l[3] != lp.height) {
            applyLayout();
            wm.updateViewLayout(view, lp);
        }
    }

    void quit() { stopSelf(); }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent != null && ACTION_SHOW.equals(intent.getAction()) && view != null) {
            PanelView.nShow();   // la notificacion restaura el panel si estaba minimizado
            relayout();
            view.invalidate();
        }
        return START_STICKY;
    }

    @Override
    public void onConfigurationChanged(Configuration c) {
        super.onConfigurationChanged(c);
        if (view == null) return;
        initScreen();
        relayout();
        view.invalidate();
    }

    @Override
    public void onDestroy() {
        if (view != null && wm != null) {
            try { wm.removeView(view); } catch (RuntimeException ignored) { }
        }
        super.onDestroy();
    }

    // ---- notificacion persistente (obligatoria para el servicio en primer plano)
    private void startAsForeground() {
        NotificationManager nm = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        Notification.Builder b;
        if (Build.VERSION.SDK_INT >= 26) {
            nm.createNotificationChannel(new NotificationChannel(CHANNEL, "Panel flotante", NotificationManager.IMPORTANCE_LOW));
            b = new Notification.Builder(this, CHANNEL);
        } else {
            b = new Notification.Builder(this);
        }
        Intent show = new Intent(this, OverlayService.class).setAction(ACTION_SHOW);
        PendingIntent pi = PendingIntent.getService(this, 0, show, PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT);
        Notification n = b.setSmallIcon(android.R.drawable.ic_dialog_info)
                .setContentTitle("Ranking de manos activo")
                .setContentText("Toca para mostrar el panel. Para cerrarlo usa la X del panel.")
                .setContentIntent(pi)
                .setOngoing(true)
                .build();
        if (Build.VERSION.SDK_INT >= 34) startForeground(NOTIF_ID, n, 0x40000000); // FOREGROUND_SERVICE_TYPE_SPECIAL_USE
        else startForeground(NOTIF_ID, n);
    }
}
