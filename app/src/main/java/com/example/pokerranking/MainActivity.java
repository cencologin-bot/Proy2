package com.example.pokerranking;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.widget.Toast;

/** Pide los permisos necesarios, arranca el servicio y se cierra. */
public class MainActivity extends Activity {
    private boolean askedOverlay, askedNotif;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (!Settings.canDrawOverlays(this)) {
            if (askedOverlay) {   // volvio de Ajustes sin conceder el permiso
                Toast.makeText(this, "Se necesita el permiso de superposici\u00F3n", Toast.LENGTH_LONG).show();
                finish();
                return;
            }
            askedOverlay = true;
            Toast.makeText(this, "Activa \"Mostrar sobre otras apps\"", Toast.LENGTH_LONG).show();
            startActivity(new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, Uri.parse("package:" + getPackageName())));
            return;
        }
        if (Build.VERSION.SDK_INT >= 33 && !askedNotif
                && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) {
            askedNotif = true;
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS}, 1);
            return;
        }
        launch();
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] perms, int[] res) {
        launch();   // con o sin notificaciones visibles, el servicio funciona
    }

    private void launch() {
        Intent i = new Intent(this, OverlayService.class);
        if (Build.VERSION.SDK_INT >= 26) startForegroundService(i); else startService(i);
        finish();
    }
}
