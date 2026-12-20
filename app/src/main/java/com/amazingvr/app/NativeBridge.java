package com.amazingvr.app;

import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.view.Surface;

/** JNI entry points into the native Vulkan renderer. */
public final class NativeBridge {
    static {
        System.loadLibrary("amazing");
    }

    private NativeBridge() {}

    public static native boolean attachSurface(Surface surface, AssetManager assets, int width, int height);
    public static native void resize(int width, int height);
    public static native void detachSurface();
    public static native void setPaused(boolean paused);

    public static native void setEffect(int index);
    public static native void setOutputMode(int mode);
    public static native void setPalette(int paletteIndex);
    public static native void setParams(float[] params);
    public static native void setSensors(float[] rotMatrix, float[] gyro, float[] accel, float[] linear);
    public static native void setAudio(float[] audio); // {level, bass, mid, treble, beat}
    public static native void setDisplayMetrics(float xdpi, float ydpi);
    public static native void setPointer(float x, float y, float dx, float dy, int action);
    public static native void resetView();
    public static native void resetCamera();
    public static native void setMenuState(boolean visible, boolean recenter);
    public static native void setMenuTexture(Bitmap bitmap);
    public static native void getMenuHit(float[] out);
    public static native boolean pickMenu(float sx, float sy, float[] out);
    public static native void getStats(float[] out);
    public static native String getRendererInfo();
}
