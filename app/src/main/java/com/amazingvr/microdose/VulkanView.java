package com.amazingvr.microdose;

import android.content.Context;
import android.content.res.AssetManager;
import android.util.AttributeSet;
import android.util.Log;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

/** SurfaceView whose pixels are produced by the native Vulkan renderer. */
public final class VulkanView extends SurfaceView implements SurfaceHolder.Callback {
    public interface Listener {
        void onVulkanSurfaceChanged(boolean ready, int width, int height);
        void onCanvasTouch(int action, float x, float y, float dx, float dy);
    }

    private static final String TAG = "VulkanView";
    private final AssetManager assets;
    private Listener listener;
    private boolean attached;
    private int width;
    private int height;
    private boolean paused;
    private int activePointerId = -1;
    private float lastX, lastY;

    public VulkanView(Context context) {
        super(context);
        assets = context.getAssets();
        init();
    }

    public VulkanView(Context context, AttributeSet attrs) {
        super(context, attrs);
        assets = context.getAssets();
        init();
    }

    private void init() {
        setFocusable(true);
        setFocusableInTouchMode(true);
        setKeepScreenOn(true);
        getHolder().addCallback(this);
        setZOrderMediaOverlay(false);
    }

    public void setListener(Listener l) {
        listener = l;
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        Surface surface = holder.getSurface();
        width = getWidth() > 0 ? getWidth() : 1280;
        height = getHeight() > 0 ? getHeight() : 720;
        Log.i(TAG, "surfaceCreated " + width + "x" + height);
        attached = NativeBridge.attachSurface(surface, assets, width, height);
        if (attached) {
            NativeBridge.setPaused(paused);
            if (listener != null) listener.onVulkanSurfaceChanged(true, width, height);
        } else {
            if (listener != null) listener.onVulkanSurfaceChanged(false, 0, 0);
        }
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int w, int h) {
        Log.i(TAG, "surfaceChanged " + w + "x" + h);
        width = w;
        height = h;
        if (attached) {
            NativeBridge.resize(w, h);
            if (listener != null) listener.onVulkanSurfaceChanged(true, w, h);
        }
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        Log.i(TAG, "surfaceDestroyed");
        if (attached) {
            NativeBridge.detachSurface();
            attached = false;
        }
        if (listener != null) listener.onVulkanSurfaceChanged(false, 0, 0);
    }

    public void setPaused(boolean p) {
        paused = p;
        if (attached) NativeBridge.setPaused(p);
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (listener == null) return false;
        int w = Math.max(1, getWidth());
        int h = Math.max(1, getHeight());
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                activePointerId = event.getPointerId(0);
                lastX = event.getX(0);
                lastY = event.getY(0);
                listener.onCanvasTouch(1, lastX / w, lastY / h, 0f, 0f);
                return true;
            case MotionEvent.ACTION_MOVE: {
                int idx = event.findPointerIndex(activePointerId);
                if (idx < 0) idx = 0;
                float x = event.getX(idx);
                float y = event.getY(idx);
                float dx = (x - lastX) / w;
                float dy = (y - lastY) / h;
                lastX = x;
                lastY = y;
                listener.onCanvasTouch(0, x / w, y / h, dx, dy);
                return true;
            }
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL: {
                int idx = event.findPointerIndex(activePointerId);
                if (idx < 0) idx = 0;
                float x = event.getX(idx);
                float y = event.getY(idx);
                listener.onCanvasTouch(2, x / w, y / h, 0f, 0f);
                activePointerId = -1;
                return true;
            }
            case MotionEvent.ACTION_POINTER_UP:
                return true;
            default:
                return true;
        }
    }
}
