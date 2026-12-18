package com.amazingvr.microdose;

import android.app.Activity;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;

/**
 * Microdose Vulkan Lab — native Vulkan 1.1 renderer with gyroscope/motion-reactive
 * modulation, 17 visual effects, a full post-process chain and four output modes
 * (flat/VJ, stereo VR, 360° equirectangular and fulldome).
 */
public final class MainActivity extends Activity implements VulkanView.Listener {
    private static final String TAG = "MicrodoseMain";
    public static final int EFFECT_COUNT = 17;

    public final float[] params = new float[16];
    private VulkanView vulkanView;
    private ControlOverlay overlay;
    private SensorController sensors;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final float[] statsScratch = new float[16];
    private int effectIndex = 0;
    private int outputMode = 0; // 0 flat/VJ, 1 stereo VR, 2 equirect 360, 3 fulldome
    private boolean autoTour = false;
    public int selectedPaletteShown = 0;

    private final Runnable tourRunnable = new Runnable() {
        @Override public void run() {
            if (!autoTour) return;
            selectEffect((effectIndex + 1) % EFFECT_COUNT);
            handler.postDelayed(this, 8500);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        initDefaultParams();

        FrameLayout root = new FrameLayout(this);
        vulkanView = new VulkanView(this);
        vulkanView.setListener(this);
        root.addView(vulkanView, new FrameLayout.LayoutParams(-1, -1));

        overlay = new ControlOverlay(this, this);
        root.addView(overlay, new FrameLayout.LayoutParams(-1, -1));
        setContentView(root);
        hideSystemBars();

        sensors = new SensorController(this, (rot, gyro, accel, linear) ->
                NativeBridge.setSensors(rot, gyro, accel, linear));

        // Push defaults as soon as the renderer may already exist.
        applyParams();
        NativeBridge.setEffect(effectIndex);
        NativeBridge.setOutputMode(outputMode);
        Log.i(TAG, "Sensors: " + sensors.describeSensors());
    }

    private void initDefaultParams() {
        params[0] = 1.0f;    // time dilation
        params[1] = 1.0f;    // motion reactivity
        params[2] = 0.72f;   // bloom intensity
        params[3] = 1.0f;    // bloom threshold
        params[4] = 0.0f;    // exposure compensation (EV)
        params[5] = 0.0f;    // mirror post-process
        params[6] = 0.0f;    // depth grade
        params[7] = 0.0f;    // LUT
        params[8] = 0.0f;    // fader alpha
        params[9] = 1.0f;    // auto palette cycling (every 8 beats)
        params[10] = 1.0f;   // sensors on
        params[11] = 0.17f;  // VR lens pre-distortion k
        params[12] = 0.0f;   // LUT look (0 jewel, 1 ember, 2 glacier)
        params[13] = 2.0f;   // mirror X count
        params[14] = 2.0f;   // mirror Y count
        params[15] = 0.0f;   // fader colour (0 black, 1 white)
    }

    private void hideSystemBars() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController c = getWindow().getInsetsController();
            if (c != null) {
                c.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        hideSystemBars();
        if (vulkanView != null) vulkanView.setPaused(false);
        if (sensors != null) sensors.start();
        if (overlay != null) overlay.startHud();
        applyParams();
        NativeBridge.setEffect(effectIndex);
        NativeBridge.setOutputMode(outputMode);
    }

    @Override
    protected void onPause() {
        if (overlay != null) overlay.stopHud();
        if (sensors != null) sensors.stop();
        handler.removeCallbacks(tourRunnable);
        if (vulkanView != null) vulkanView.setPaused(true);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        handler.removeCallbacksAndMessages(null);
        if (overlay != null) overlay.onDestroy();
        super.onDestroy();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }

    // ---------------- VulkanView.Listener
    @Override
    public void onVulkanSurfaceChanged(boolean ready, int width, int height) {
        Log.i(TAG, "vulkan surface ready=" + ready + " " + width + "x" + height);
        if (ready) {
            applyParams();
            NativeBridge.setEffect(effectIndex);
            NativeBridge.setOutputMode(outputMode);
            runOnUiThread(() -> {
                if (overlay != null) overlay.refreshAll();
            });
        }
    }

    @Override
    public void onCanvasTouch(int action, float x, float y, float dx, float dy) {
        if (!overlay.isUiVisible()) {
            if (action == 1) overlay.showUi();
            return;
        }
        NativeBridge.setPointer(x, y, dx, dy, action);
        if (outputMode == 1) overlay.showUi(); // resets auto-hide timer in VR
    }

    // ---------------- Actions used by ControlOverlay
    public int currentEffect() { return effectIndex; }
    public int outputMode() { return outputMode; }
    public boolean isAutoTour() { return autoTour; }
    public void pullStats(float[] out) { NativeBridge.getStats(out); }

    public void selectEffect(int index) {
        if (index < 0 || index >= EFFECT_COUNT) return;
        effectIndex = index;
        NativeBridge.setEffect(index);
        overlay.refreshEffectInfo();
        if (autoTour) {
            handler.removeCallbacks(tourRunnable);
            handler.postDelayed(tourRunnable, 8500);
        }
    }

    public void selectOutputMode(int mode) {
        if (mode < 0 || mode > 3) return;
        outputMode = mode;
        NativeBridge.setOutputMode(mode);
        overlay.refreshToolButtons();
        if (mode == 1) {
            // Stereo VR gets a clean view after a short grace period; tap the canvas to bring UI back.
            overlay.scheduleAutoHide(5000);
        } else {
            overlay.cancelOverlayAutoHide();
        }
    }

    public void nextPalette() {
        params[9] = 0.0f; // manual palette choice disables auto cycling
        int next = (selectedPaletteShown + 1) % ControlOverlay.PALETTE_NAMES.length;
        NativeBridge.setPalette(next);
        applyParams();
        overlay.refreshControls();
        overlay.refreshToolButtons();
    }

    public void toggleAutoTour() {
        autoTour = !autoTour;
        handler.removeCallbacks(tourRunnable);
        if (autoTour) handler.postDelayed(tourRunnable, 1200);
        overlay.refreshToolButtons();
    }

    public void toggleSensors() {
        params[10] = params[10] > 0.5f ? 0.0f : 1.0f;
        applyParams();
        overlay.refreshToolButtons();
        overlay.refreshControls();
    }

    public void applyParams() {
        NativeBridge.setParams(params);
    }

    public void resetView() {
        NativeBridge.resetView();
    }

    public void cancelOverlayAutoHide() {
        overlay.cancelOverlayAutoHide();
    }
}
