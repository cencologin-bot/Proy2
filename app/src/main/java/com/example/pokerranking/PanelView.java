package com.example.pokerranking;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.view.MotionEvent;
import android.view.View;

/** Vista fina: todo el dibujo y la logica del panel estan en C++ (render.h). */
public class PanelView extends View {
    static {
        System.loadLibrary("pokerpanel");
    }

    static native void nInit(int w, int h, float density);
    static native int[] nLayout();
    static native boolean nRender(Bitmap bmp);
    static native int nTouch(int action, float rawX, float rawY);
    static native void nShow();

    private final OverlayService service;
    private Bitmap bmp;

    public PanelView(Context ctx, OverlayService service) {
        super(ctx);
        this.service = service;
    }

    @Override
    protected void onDraw(Canvas canvas) {
        int[] l = nLayout();
        if (l[2] <= 0 || l[3] <= 0) return;
        if (bmp == null || bmp.getWidth() != l[2] || bmp.getHeight() != l[3]) {
            if (bmp != null) bmp.recycle();
            bmp = Bitmap.createBitmap(l[2], l[3], Bitmap.Config.ARGB_8888);
        }
        if (nRender(bmp)) canvas.drawBitmap(bmp, 0, 0, null);
    }

    @Override
    public boolean onTouchEvent(MotionEvent ev) {
        int act;
        switch (ev.getActionMasked()) {
            case MotionEvent.ACTION_DOWN: act = 0; break;
            case MotionEvent.ACTION_MOVE: act = 1; break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL: act = 2; break;
            default: return true;
        }
        // Coordenadas de pantalla: la ventana se mueve bajo el dedo.
        int r = nTouch(act, ev.getRawX(), ev.getRawY());
        service.relayout();
        invalidate();
        if ((r & 2) != 0) service.quit();
        return true;
    }
}
