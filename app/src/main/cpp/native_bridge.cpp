#include <jni.h>
#include <android/asset_manager_jni.h>
#include <android/bitmap.h>
#include <android/native_window_jni.h>
#include <android/log.h>

#include "vulkan_renderer.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "AmazingNative", __VA_ARGS__)

static amazing::VulkanRenderer* gRenderer = nullptr;

extern "C" JNIEXPORT jboolean JNICALL
Java_com_amazingvr_app_NativeBridge_attachSurface(JNIEnv* env, jclass, jobject surface,
                                                        jobject assetManager, jint width, jint height) {
    if (gRenderer) {
        delete gRenderer;
        gRenderer = nullptr;
    }
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) return JNI_FALSE;
    AAssetManager* mgr = AAssetManager_fromJava(env, assetManager);
    gRenderer = new amazing::VulkanRenderer();
    bool ok = gRenderer->init(window, mgr, width, height);
    if (!ok) {
        delete gRenderer;
        gRenderer = nullptr;
    }
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_resize(JNIEnv*, jclass, jint width, jint height) {
    if (gRenderer) gRenderer->resize(width, height);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_detachSurface(JNIEnv*, jclass) {
    if (gRenderer) {
        gRenderer->shutdown();
        delete gRenderer;
        gRenderer = nullptr;
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setPaused(JNIEnv*, jclass, jboolean paused) {
    if (gRenderer) gRenderer->setPaused(paused);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setEffect(JNIEnv*, jclass, jint index) {
    if (gRenderer) gRenderer->setEffect(index);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setOutputMode(JNIEnv*, jclass, jint mode) {
    if (gRenderer) gRenderer->setOutputMode(mode);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setPalette(JNIEnv*, jclass, jint paletteIndex) {
    if (gRenderer) gRenderer->setPalette(paletteIndex);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setParams(JNIEnv* env, jclass, jfloatArray params) {
    if (!gRenderer || !params) return;
    jsize n = env->GetArrayLength(params);
    jfloat buf[32];
    n = n > 32 ? 32 : n;
    env->GetFloatArrayRegion(params, 0, n, buf);
    gRenderer->setParams(buf, n);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setSensors(JNIEnv* env, jclass, jfloatArray rotMatrix,
                                                     jfloatArray gyro, jfloatArray accel, jfloatArray linear) {
    if (!gRenderer) return;
    jfloat r[9] = {1,0,0, 0,1,0, 0,0,1};
    jfloat g[3] = {0,0,0}, a[3] = {0,0,0}, l[3] = {0,0,0};
    if (rotMatrix && env->GetArrayLength(rotMatrix) >= 9) env->GetFloatArrayRegion(rotMatrix, 0, 9, r);
    if (gyro && env->GetArrayLength(gyro) >= 3) env->GetFloatArrayRegion(gyro, 0, 3, g);
    if (accel && env->GetArrayLength(accel) >= 3) env->GetFloatArrayRegion(accel, 0, 3, a);
    if (linear && env->GetArrayLength(linear) >= 3) env->GetFloatArrayRegion(linear, 0, 3, l);
    gRenderer->setSensors(r, g, a, l);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setAudio(JNIEnv* env, jclass, jfloatArray audio) {
    if (!gRenderer || !audio) return;
    jsize n = env->GetArrayLength(audio);
    jfloat buf[5] = {0, 0, 0, 0, 0};
    n = n > 5 ? 5 : n;
    env->GetFloatArrayRegion(audio, 0, n, buf);
    gRenderer->setAudio(buf, n);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setDisplayMetrics(JNIEnv*, jclass, jfloat xdpi, jfloat ydpi) {
    if (gRenderer) gRenderer->setDisplayMetrics(xdpi, ydpi);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setPointer(JNIEnv*, jclass, jfloat x, jfloat y, jfloat dx, jfloat dy, jint action) {
    if (gRenderer) gRenderer->setPointer(x, y, dx, dy, action);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_resetView(JNIEnv*, jclass) {
    if (gRenderer) gRenderer->resetView();
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_resetCamera(JNIEnv*, jclass) {
    if (gRenderer) gRenderer->resetCamera();
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setMenuState(JNIEnv*, jclass, jboolean visible, jboolean recenter) {
    if (gRenderer) gRenderer->setMenuState(visible == JNI_TRUE, recenter == JNI_TRUE);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_setMenuTexture(JNIEnv* env, jclass, jobject bitmap) {
    if (!gRenderer || !bitmap) return;
    AndroidBitmapInfo info{};
    if (AndroidBitmap_getInfo(env, bitmap, &info) != ANDROID_BITMAP_RESULT_SUCCESS) return;
    if (info.format != ANDROID_BITMAP_FORMAT_RGBA_8888) return;
    void* pixels = nullptr;
    if (AndroidBitmap_lockPixels(env, bitmap, &pixels) != ANDROID_BITMAP_RESULT_SUCCESS) return;
    if (pixels) gRenderer->setMenuTexture(static_cast<int>(info.width), static_cast<int>(info.height),
                                          static_cast<const uint8_t*>(pixels), static_cast<int>(info.stride));
    AndroidBitmap_unlockPixels(env, bitmap);
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_getMenuHit(JNIEnv* env, jclass, jfloatArray out) {
    if (!out) return;
    float hit[4] = {0, 0, 0, 0};
    if (gRenderer) gRenderer->getMenuHit(hit);
    jsize n = env->GetArrayLength(out);
    if (n > 4) n = 4;
    env->SetFloatArrayRegion(out, 0, n, hit);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_amazingvr_app_NativeBridge_pickMenu(JNIEnv* env, jclass, jfloat sx, jfloat sy, jfloatArray out) {
    if (!out) return JNI_FALSE;
    float hit[4] = {0, 0, 0, 0};
    bool ok = gRenderer && gRenderer->pickMenu(sx, sy, hit);
    jsize n = env->GetArrayLength(out);
    if (n > 4) n = 4;
    env->SetFloatArrayRegion(out, 0, n, hit);
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_amazingvr_app_NativeBridge_getStats(JNIEnv* env, jclass, jfloatArray out) {
    if (!out) return;
    float stats[24] = {0};
    if (gRenderer) gRenderer->getStats(stats);
    jsize n = env->GetArrayLength(out);
    if (n > 24) n = 24;
    env->SetFloatArrayRegion(out, 0, n, stats);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_amazingvr_app_NativeBridge_getRendererInfo(JNIEnv* env, jclass) {
    std::string info = gRenderer ? gRenderer->rendererInfo() : std::string("No renderer");
    return env->NewStringUTF(info.c_str());
}
