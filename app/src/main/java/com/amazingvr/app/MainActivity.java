package com.amazingvr.app;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.OpenableColumns;
import android.util.DisplayMetrics;
import android.util.Log;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.Toast;

/**
 * Amazing — native Vulkan 1.1 renderer with gyroscope/motion and live audio reactivity
 * (microphone FFT or picked music file), 17 visual effects, a full post-process chain,
 * four output modes (flat/VJ, stereo VR with a gaze-driven scene menu, 360° equirectangular
 * and fulldome) and an interactive thumbnail/settings scene browser.
 */
public final class MainActivity extends Activity implements VulkanView.Listener {
    private static final String TAG = "AmazingMain";
    public static final int EFFECT_COUNT = 17;

    private static final int REQ_AUDIO_PERMISSION = 4101;
    private static final int REQ_PICK_AUDIO = 4102;
    private static final int AUDIO_ACTION_NONE = 0;
    private static final int AUDIO_ACTION_MIC = 1;
    private static final int AUDIO_ACTION_FILE = 2;

    public final float[] params = new float[16];
    private VulkanView vulkanView;
    private ControlOverlay overlay;
    private SceneMenuOverlay sceneMenu;
    private SensorController sensors;
    private AudioAnalyzer audioAnalyzer;
    private int pendingAudioAction = AUDIO_ACTION_NONE;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final float[] statsScratch = new float[24];
    // Canvas tap-vs-drag tracking (a short click with little movement recenters the camera).
    private static final float TAP_SLOP = 0.022f;
    private static final long TAP_MAX_MS = 380L;
    private boolean canvasGestureActive = false;
    private boolean canvasGestureMoved = false;
    private float canvasDownX = 0f, canvasDownY = 0f;
    private long canvasDownMs = 0L;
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

        sceneMenu = new SceneMenuOverlay(this, this);
        root.addView(sceneMenu, new FrameLayout.LayoutParams(-1, -1));

        setContentView(root);
        hideSystemBars();

        audioAnalyzer = new AudioAnalyzer(this);
        audioAnalyzer.setStatusListener((mode, detail) -> runOnUiThread(this::onAudioSourceChanged));

        sensors = new SensorController(this, (rot, gyro, accel, linear) ->
                NativeBridge.setSensors(rot, gyro, accel, linear));
        if (sceneMenu != null) sceneMenu.setGazeAvailable(sensors.hasRotationSensor());

        // Pass the physical display DPI so VR can align each eye's optical centre with the
        // viewer lenses instead of the (usually much wider) screen half centres.
        pushDisplayMetrics();
        // Push defaults as soon as the renderer may already exist.
        applyParams();
        NativeBridge.setEffect(effectIndex);
        NativeBridge.setOutputMode(outputMode);
        Log.i(TAG, "Sensors: " + sensors.describeSensors());
    }

    private void initDefaultParams() {
        params[0] = 1.0f;    // time dilation
        params[1] = 1.0f;    // motion reactivity / audio-linked drive gain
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
        if (overlay != null) { overlay.startHud(); overlay.refreshAll(); }
        pushDisplayMetrics();
        applyParams();
        NativeBridge.setEffect(effectIndex);
        NativeBridge.setOutputMode(outputMode);
    }

    @Override
    protected void onPause() {
        if (overlay != null) overlay.stopHud();
        if (sensors != null) sensors.stop();
        if (audioAnalyzer != null) audioAnalyzer.stop();
        handler.removeCallbacks(tourRunnable);
        if (vulkanView != null) vulkanView.setPaused(true);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        handler.removeCallbacksAndMessages(null);
        if (audioAnalyzer != null) audioAnalyzer.release();
        if (sceneMenu != null) sceneMenu.shutdown();
        if (overlay != null) overlay.onDestroy();
        super.onDestroy();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemBars();
    }

    @Override
    public void onBackPressed() {
        if (sceneMenu != null && sceneMenu.isOpen()) {
            closeSceneMenu();
            return;
        }
        super.onBackPressed();
    }

    // ---------------- VulkanView.Listener
    @Override
    public void onVulkanSurfaceChanged(boolean ready, int width, int height) {
        Log.i(TAG, "vulkan surface ready=" + ready + " " + width + "x" + height);
        if (ready) {
            pushDisplayMetrics();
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
        if (sceneMenu != null && sceneMenu.isOpen()) return;
        if (action == 1) {
            if (!overlay.isUiVisible()) {
                // A tap on the bare canvas reveals the UI / VR menu and also recentres.
                if (outputMode == 1) openSceneMenu(); // one tap in VR opens the gaze scene menu
                else overlay.showUi();
                canvasGestureActive = false;
                resetCamera();
                return;
            }
            canvasGestureActive = true;
            canvasGestureMoved = false;
            canvasDownX = x;
            canvasDownY = y;
            canvasDownMs = SystemClock.uptimeMillis();
            NativeBridge.setPointer(x, y, dx, dy, action);
            if (outputMode == 1) overlay.showUi(); // resets auto-hide timer in VR
            return;
        }
        if (!canvasGestureActive) return;
        if (action == 0) {
            float ddx = x - canvasDownX, ddy = y - canvasDownY;
            if (ddx * ddx + ddy * ddy > TAP_SLOP * TAP_SLOP) canvasGestureMoved = true;
            NativeBridge.setPointer(x, y, dx, dy, action);
            if (outputMode == 1) overlay.showUi();
            return;
        }
        if (action == 2) {
            boolean tap = !canvasGestureMoved
                    && (SystemClock.uptimeMillis() - canvasDownMs) <= TAP_MAX_MS
                    && overlay.isUiVisible();
            NativeBridge.setPointer(x, y, dx, dy, action);
            canvasGestureActive = false;
            if (tap) resetCamera();
        }
    }

    /** Recentres drag-look onto the latest sensor forward direction (no energy reset). */
    public void resetCamera() {
        NativeBridge.resetCamera();
    }

    // ---------------- Actions used by ControlOverlay / SceneMenuOverlay
    public int currentEffect() { return effectIndex; }
    public int outputMode() { return outputMode; }
    public boolean isAutoTour() { return autoTour; }
    public void pullStats(float[] out) { NativeBridge.getStats(out); }

    public AudioAnalyzer audioAnalyzer() { return audioAnalyzer; }
    public String audioModeLabel() { return audioAnalyzer != null ? audioAnalyzer.modeLabel() : "SYNTH"; }
    public String audioDetail() { return audioAnalyzer != null ? audioAnalyzer.getDetail() : "synthetic clock"; }
    public String audioButtonLabel() { return "AUDIO: " + audioModeLabel(); }
    public int audioMode() { return audioAnalyzer != null ? audioAnalyzer.getMode() : AudioAnalyzer.MODE_OFF; }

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

    /** Called from the scene menu: switch immediately and reveal the scene. */
    public void selectEffectFromMenu(int index) {
        selectEffect(index);
        closeSceneMenu();
    }

    public void selectOutputMode(int mode) {
        if (mode < 0 || mode > 3) return;
        outputMode = mode;
        NativeBridge.setOutputMode(mode);
        overlay.refreshToolButtons();
        if (mode == 1) {
            // Stereo VR opens the gaze-driven scene menu straight away; after closing it the
            // clean stereo scene remains until the user taps the canvas to bring controls back.
            overlay.cancelOverlayAutoHide();
            openSceneMenu();
        } else {
            if (sceneMenu != null && sceneMenu.isOpen()) sceneMenu.close();
            overlay.cancelOverlayAutoHide();
            overlay.setUiVisible(true);
        }
    }

    public void openSceneMenu() {
        if (sceneMenu == null || sceneMenu.isOpen()) return;
        overlay.cancelOverlayAutoHide();
        overlay.setUiVisible(false);
        // Anchor the 3D world-space panel to the current camera forward and show it.
        NativeBridge.setMenuState(true, true);
        sceneMenu.open();
        Log.i(TAG, "scene menu opened mode=" + outputMode);
    }

    /** Re-anchors the 3D menu panel to the current camera forward (native side). */
    public void recenterMenuPose() {
        NativeBridge.setMenuState(true, true);
    }

    public void pullMenuHit(float[] out) {
        NativeBridge.getMenuHit(out);
    }

    public boolean pickMenu(float sx, float sy, float[] out) {
        return NativeBridge.pickMenu(sx, sy, out);
    }

    public void closeSceneMenu() {
        if (sceneMenu != null) sceneMenu.close();
        if (outputMode == 1) {
            overlay.cancelOverlayAutoHide();
            overlay.setUiVisible(false);
        } else {
            overlay.setUiVisible(true);
            overlay.refreshAll();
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

    public void prevPalette() {
        params[9] = 0.0f;
        int prev = (selectedPaletteShown + ControlOverlay.PALETTE_NAMES.length - 1) % ControlOverlay.PALETTE_NAMES.length;
        NativeBridge.setPalette(prev);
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

    public void refreshOverlayControls() {
        if (overlay != null) {
            overlay.refreshControls();
            overlay.refreshToolButtons();
        }
    }

    public void applyParams() {
        NativeBridge.setParams(params);
    }

    private void pushDisplayMetrics() {
        DisplayMetrics dm = getResources().getDisplayMetrics();
        if (dm != null) NativeBridge.setDisplayMetrics(dm.xdpi, dm.ydpi);
    }

    public void resetView() {
        NativeBridge.resetView();
    }

    public void cancelOverlayAutoHide() {
        overlay.cancelOverlayAutoHide();
    }

    // ---------------- Audio source selection (mic / picked music file)
    public void cycleAudioSource() {
        int mode = audioMode();
        if (mode == AudioAnalyzer.MODE_OFF) setAudioMode(AudioAnalyzer.MODE_MIC);
        else if (mode == AudioAnalyzer.MODE_MIC) setAudioMode(AudioAnalyzer.MODE_FILE);
        else setAudioMode(AudioAnalyzer.MODE_OFF);
    }

    public void setAudioMode(int mode) {
        if (audioAnalyzer == null) return;
        if (mode == AudioAnalyzer.MODE_OFF) {
            pendingAudioAction = AUDIO_ACTION_NONE;
            audioAnalyzer.stop();
            onAudioSourceChanged();
            return;
        }
        pendingAudioAction = (mode == AudioAnalyzer.MODE_MIC) ? AUDIO_ACTION_MIC : AUDIO_ACTION_FILE;
        if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO}, REQ_AUDIO_PERMISSION);
            return;
        }
        runAudioAction(pendingAudioAction);
    }

    private void runAudioAction(int action) {
        pendingAudioAction = AUDIO_ACTION_NONE;
        if (action == AUDIO_ACTION_MIC) {
            audioAnalyzer.startMic();
            onAudioSourceChanged();
            overlay.cancelOverlayAutoHide();
        } else if (action == AUDIO_ACTION_FILE) {
            openAudioPicker();
        }
    }

    private void openAudioPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("audio/*");
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        try {
            startActivityForResult(intent, REQ_PICK_AUDIO);
        } catch (Throwable t) {
            Log.w(TAG, "No document picker available", t);
            Toast.makeText(this, "No file picker available", Toast.LENGTH_SHORT).show();
            onAudioSourceChanged();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_AUDIO && resultCode == RESULT_OK && data != null) {
            Uri uri = data.getData();
            if (uri != null) {
                String name = queryDisplayName(uri);
                audioAnalyzer.playFile(uri, name);
                onAudioSourceChanged();
            }
        }
    }

    private String queryDisplayName(Uri uri) {
        try (Cursor c = getContentResolver().query(uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst()) {
                int idx = c.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (idx >= 0) {
                    String v = c.getString(idx);
                    if (v != null && !v.isEmpty()) return v;
                }
            }
        } catch (Throwable ignored) { }
        String last = uri.getLastPathSegment();
        return last != null ? last : "picked music";
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_AUDIO_PERMISSION) {
            boolean granted = grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED;
            if (granted) {
                runAudioAction(pendingAudioAction);
            } else {
                pendingAudioAction = AUDIO_ACTION_NONE;
                Toast.makeText(this, "Microphone permission is needed for mic or audio FFT input", Toast.LENGTH_LONG).show();
                onAudioSourceChanged();
            }
        }
    }

    private void onAudioSourceChanged() {
        if (overlay != null) {
            overlay.refreshToolButtons();
            overlay.refreshControls();
        }
        if (sceneMenu != null) sceneMenu.refreshAudio();
    }
}
