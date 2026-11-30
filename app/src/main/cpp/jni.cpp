// jni.cpp - Puente JNI: el servicio Java solo aloja la ventana superpuesta;
// todo el dibujo y la logica del panel viven en C++ (render.h).
#include <android/bitmap.h>
#include <jni.h>

#include <algorithm>
#include <cstring>

#include "render.h"

static pk::Ui g_ui;
static pk::Canvas g_win;

#define JNI_FN(ret, name) extern "C" JNIEXPORT ret JNICALL Java_com_example_pokerranking_PanelView_##name

JNI_FN(void, nInit)(JNIEnv*, jclass, jint w, jint h, jfloat density) { g_ui.resize(w, h, density); }

JNI_FN(jintArray, nLayout)(JNIEnv* e, jclass) {
    pk::Ui::WinRect r = g_ui.windowRect();
    jint v[4] = {r.x, r.y, r.w, r.h};
    jintArray a = e->NewIntArray(4);
    e->SetIntArrayRegion(a, 0, 4, v);
    return a;
}

JNI_FN(jboolean, nRender)(JNIEnv* e, jclass, jobject bmp) {
    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(e, bmp, &info) < 0 || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888) return JNI_FALSE;
    g_ui.composeWindow(g_win);
    if ((int)info.width != g_win.w || (int)info.height != g_win.h) return JNI_FALSE;
    void* px = nullptr;
    if (AndroidBitmap_lockPixels(e, bmp, &px) < 0) return JNI_FALSE;
    for (int y = 0; y < g_win.h; ++y)
        std::memcpy(static_cast<char*>(px) + (size_t)y * info.stride, &g_win.px[(size_t)y * g_win.w], (size_t)g_win.w * 4);
    AndroidBitmap_unlockPixels(e, bmp);
    return JNI_TRUE;
}

// Devuelve bit 2 si el usuario confirmo el cierre.
JNI_FN(jint, nTouch)(JNIEnv*, jclass, jint action, jfloat x, jfloat y) {
    g_ui.touch(action, x, y);
    return g_ui.quit ? 2 : 0;
}

JNI_FN(void, nPinch)(JNIEnv*, jclass, jfloat k) { g_ui.pinch(k); }

JNI_FN(void, nShow)(JNIEnv*, jclass) { g_ui.show(); }
