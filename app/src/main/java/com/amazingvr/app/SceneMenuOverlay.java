package com.amazingvr.app;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PorterDuff;
import android.graphics.Rect;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.Handler;
import android.os.Looper;
import android.view.MotionEvent;
import android.view.View;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Interactive 3D scene menu controller.
 *
 * The menu UI (thumbnails + live settings + audio controls + reticle) is painted into an 800x720
 * bitmap and uploaded to the native Vulkan renderer, which draws it as a textured quad fixed in the
 * 3D world in front of the viewer (same world-space panel idea as infinity-edge-web's VR menu).
 * Both VR eyes ray-cast the panel independently, giving real stereo parallax and lens-matched
 * pre-distortion inside the post shader. This View itself is a transparent touch-capture layer:
 *  - VR: head gaze ray (computed natively from the sensors) picks the hovered item and dwell selects;
 *        touch uses the native inverse ray-pick. Looking away re-centres the panel after a timeout.
 *  - Flat: touch ray-picks the 3D panel directly; tapping outside re-centres the panel.
 */
public final class SceneMenuOverlay extends View {
    private static final float VW = 800f, VH = 720f;
    private static final long DWELL_MS = 1100L;
    private static final long LOCKOUT_MS = 650L;
    private static final float FOCUS_HYSTERESIS = 8f;
    private static final long OFF_PANEL_RECENTER_MS = 2600L;

    private static final String[] THUMB_FILES = {
            "01_lotus_mandala.webp", "02_helix_spirals.webp", "03_flowing_ribbons.webp",
            "04_swarm_vortex.webp", "05_particle_fields.webp", "06_zome_portals.webp",
            "07_alchemy_pulse.webp", "08_chromatic_breath.webp", "09_turing_bloom.webp",
            "10_cymatic_corolla.webp", "11_lumen_roots.webp", "12_mycelial_choir.webp",
            "13_prism_splat_blossom.webp", "14_einstein_corolla.webp", "15_parallax_zome.webp",
            "16_dreamweave.webp", "17_aurora_mycelium.webp"
    };

    // Item types
    private static final int T_SCENE = 0, T_CLOSE = 1, T_AUDIO = 2, T_PAL_PREV = 3, T_PAL_NEXT = 4,
            T_MOTION = 5, T_PARAM = 6, T_TOGGLE = 7, T_MODE = 8, T_RECENTER = 9;

    private static final int COL_TEXT = 0xFFF3F0FF;
    private static final int COL_MUTED = 0xFFA9B6D8;
    private static final int COL_DIM = 0xFF6C7BA0;
    private static final int COL_ACCENT = 0xFF42F5E6;
    private static final int COL_ACCENT_DARK = 0xFF06131A;
    private static final int COL_GOLD = 0xFFFFC857;
    private static final int COL_PINK = 0xFFFF5CB8;
    private static final int COL_PANEL = 0xF20C1024;
    private static final int COL_BORDER = 0xAA3A4688;
    private static final int COL_BTN = 0xDD1A2040;
    private static final int COL_BTN_HOVER = 0xFF2A3468;

    private final MainActivity activity;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final float[] stats = new float[24];
    private final float[] hitBuf = new float[4];
    private final float[] pickBuf = new float[4];

    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint stroke = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint textPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint bmpPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Typeface tfHead = Typeface.create("sans-serif-condensed", Typeface.BOLD);
    private final Typeface tfBold = Typeface.create("sans-serif", Typeface.BOLD);
    private final Typeface tfMono = Typeface.create("monospace", Typeface.BOLD);
    private final Typeface tfMonoReg = Typeface.create("monospace", Typeface.NORMAL);
    private final Path clipPath = new Path();

    private final Bitmap[] thumbs = new Bitmap[MainActivity.EFFECT_COUNT];
    private volatile boolean destroyed = false;

    private final List<Item> items = new ArrayList<>();
    private final RectF panelRect = new RectF(8, 8, 792, 712);
    private final RectF settingsRect = new RectF(24, 396, 776, 686);

    private boolean open = false;
    private int hovered = -1;
    private long hoverStartMs = 0L;
    private long lockoutUntilMs = 0L;
    private float dwellProgress = 0f;

    // World-space gaze / touch hit on the 3D panel (UI virtual pixels, 800x720).
    private volatile boolean gazeAvailable = true;
    private boolean hitOnPanel = false;
    private float hitX = VW * 0.5f, hitY = VH * 0.5f;
    private long offPanelSinceMs = 0L;

    // UI texture painted here and uploaded to Vulkan for the 3D panel.
    private Bitmap menuBitmap;
    private Canvas menuCanvas;

    private static final class Item {
        int type;
        int value;      // scene index / audio mode / param index
        float delta;    // parameter delta
        final RectF rect = new RectF();
        Item(int type, int value, float delta, float l, float t, float r, float b) {
            this.type = type; this.value = value; this.delta = delta; rect.set(l, t, r, b);
        }
    }

    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (!open || destroyed) return;
            boolean vr = activity.outputMode() == 1;
            long now = System.currentTimeMillis();
            if (vr) {
                activity.pullMenuHit(hitBuf);
                boolean onPanel = hitBuf[2] > 0.5f;
                if (onPanel) {
                    hitX = clamp(hitBuf[0], 0f, VW);
                    hitY = clamp(hitBuf[1], 0f, VH);
                    hitOnPanel = true;
                    offPanelSinceMs = 0L;
                    int idx = itemAt(hitX, hitY);
                    if (hovered >= 0 && hovered < items.size() && idx != hovered
                            && withinExpanded(items.get(hovered).rect, hitX, hitY, FOCUS_HYSTERESIS)) {
                        idx = hovered;
                    }
                    if (now < lockoutUntilMs) {
                        hovered = idx;
                        hoverStartMs = 0L;
                        dwellProgress = 0f;
                    } else if (idx >= 0 && idx == hovered) {
                        if (hoverStartMs == 0L) hoverStartMs = now;
                        dwellProgress = Math.min(1f, (now - hoverStartMs) / (float) DWELL_MS);
                        if (dwellProgress >= 1f) {
                            activate(items.get(idx));
                            hoverStartMs = 0L;
                            dwellProgress = 0f;
                            lockoutUntilMs = now + LOCKOUT_MS;
                            hovered = -1;
                        }
                    } else {
                        hovered = idx;
                        hoverStartMs = idx >= 0 ? now : 0L;
                        dwellProgress = 0f;
                    }
                } else {
                    hitOnPanel = false;
                    hovered = -1;
                    hoverStartMs = 0L;
                    dwellProgress = 0f;
                    if (gazeAvailable && now >= lockoutUntilMs) {
                        if (offPanelSinceMs == 0L) {
                            offPanelSinceMs = now;
                        } else if (now - offPanelSinceMs >= OFF_PANEL_RECENTER_MS) {
                            // Lost the panel: re-anchor it in front of the current head direction.
                            activity.recenterMenuPose();
                            offPanelSinceMs = 0L;
                            lockoutUntilMs = now + LOCKOUT_MS;
                        }
                    }
                }
            } else {
                hitOnPanel = false;
                hovered = -1;
                hoverStartMs = 0L;
                dwellProgress = 0f;
                offPanelSinceMs = 0L;
            }
            if (open) {
                renderAndUpload();
                handler.postDelayed(this, 33);
            }
        }
    };

    public SceneMenuOverlay(Context context, MainActivity activity) {
        super(context);
        this.activity = activity;
        setVisibility(GONE);
        setClickable(true);
        setFocusable(true);
        setWillNotDraw(true); // transparent touch-capture layer; Vulkan renders the 3D panel
        menuBitmap = Bitmap.createBitmap((int) VW, (int) VH, Bitmap.Config.ARGB_8888);
        menuCanvas = new Canvas(menuBitmap);
        buildItems();
        loadThumbnails();
    }

    private void loadThumbnails() {
        Thread t = new Thread(() -> {
            AssetManager assets = getContext().getAssets();
            BitmapFactory.Options opts = new BitmapFactory.Options();
            opts.inPreferredConfig = Bitmap.Config.ARGB_8888;
            for (int i = 0; i < THUMB_FILES.length; i++) {
                if (destroyed) return;
                try (java.io.InputStream in = assets.open("thumbs/" + THUMB_FILES[i])) {
                    Bitmap bmp = BitmapFactory.decodeStream(in, null, opts);
                    if (bmp != null) thumbs[i] = bmp;
                } catch (Throwable ignored) { }
            }
            if (!destroyed) handler.post(() -> { if (open) renderAndUpload(); });
        }, "AmazingThumbs");
        t.setDaemon(true);
        t.start();
    }

    private void buildItems() {
        items.clear();
        // Header buttons: recenter, mode toggle (FLAT / VR) and close
        items.add(new Item(T_CLOSE, 0, 0, 712, 10, 782, 42));
        items.add(new Item(T_MODE, 0, 0, 632, 10, 704, 42));
        items.add(new Item(T_RECENTER, 0, 0, 532, 10, 624, 42));
        // 17 scene cards: 5 columns x 4 rows
        for (int i = 0; i < MainActivity.EFFECT_COUNT; i++) {
            int col = i % 5, row = i / 5;
            float x = 24f + col * 152f;
            float y = 56f + row * 84f;
            items.add(new Item(T_SCENE, i, 0, x, y, x + 144f, y + 76f));
        }
        // Audio row (global row 1 in settings panel)
        float ay = 406f, ah = 28f;
        items.add(new Item(T_AUDIO, AudioAnalyzer.MODE_OFF, 0, 92, ay, 160, ay + ah));
        items.add(new Item(T_AUDIO, AudioAnalyzer.MODE_MIC, 0, 164, ay, 232, ay + ah));
        items.add(new Item(T_AUDIO, AudioAnalyzer.MODE_FILE, 0, 236, ay, 304, ay + ah));
        // Palette prev/next + motion toggle
        items.add(new Item(T_PAL_PREV, 0, 0, 388, ay, 420, ay + ah));
        items.add(new Item(T_PAL_NEXT, 0, 0, 648, ay, 680, ay + ah));
        items.add(new Item(T_MOTION, 0, 0, 688, ay, 764, ay + ah));

        // Stepper sliders: 2 columns x 3 rows
        // {paramIndex, delta, min, max}
        float[][] steppers = {
                {0, 0.05f, 0.05f, 2.0f}, {1, 0.10f, 0.0f, 2.0f}, {2, 0.08f, 0.0f, 2.0f},
                {4, 0.15f, -1.5f, 1.5f}, {8, 0.08f, 0.0f, 1.0f}, {11, 0.02f, 0.0f, 0.4f}
        };
        for (int s = 0; s < steppers.length; s++) {
            int col = s / 3, row = s % 3;
            float x = col == 0 ? 36f : 414f;
            float y = 446f + row * 40f;
            int param = (int) steppers[s][0];
            float d = steppers[s][1];
            // minus button, value area, plus button
            items.add(new Item(T_PARAM, param, -d, x + 184f, y, x + 218f, y + 32f));
            items.add(new Item(T_PARAM, param, d, x + 310f, y, x + 344f, y + 32f));
        }
        // Toggle row: mirror, depth, lut, auto palette, fade white
        int[] toggles = {5, 6, 7, 9, 15};
        for (int t = 0; t < toggles.length; t++) {
            float x = 36f + t * 148f;
            items.add(new Item(T_TOGGLE, toggles[t], 0, x, 572f, x + 140f, 604f));
        }
    }

    public boolean isOpen() { return open; }

    public void open() {
        if (open) return;
        open = true;
        hovered = -1;
        hoverStartMs = 0L;
        dwellProgress = 0f;
        lockoutUntilMs = 0L;
        offPanelSinceMs = 0L;
        hitOnPanel = false;
        hitX = VW * 0.5f;
        hitY = VH * 0.5f;
        setVisibility(VISIBLE);
        renderAndUpload();
        handler.removeCallbacks(tick);
        handler.post(tick);
    }

    /** Enables/disables head-tracked gaze (e.g. when the device has no rotation-vector sensor). */
    public void setGazeAvailable(boolean available) {
        gazeAvailable = available;
        if (!available) {
            hitOnPanel = false;
            offPanelSinceMs = 0L;
            hovered = -1;
            hoverStartMs = 0L;
            dwellProgress = 0f;
        }
        if (open) renderAndUpload();
    }

    /** Re-anchors the 3D panel in front of the current view. */
    public void recenterGaze() {
        activity.recenterMenuPose();
        offPanelSinceMs = 0L;
        hovered = -1;
        hoverStartMs = 0L;
        dwellProgress = 0f;
        lockoutUntilMs = System.currentTimeMillis() + LOCKOUT_MS;
        if (open) renderAndUpload();
    }

    public void close() {
        if (open) {
            open = false;
            hovered = -1;
            hoverStartMs = 0L;
            dwellProgress = 0f;
            offPanelSinceMs = 0L;
            hitOnPanel = false;
            handler.removeCallbacks(tick);
        }
        NativeBridge.setMenuState(false, false);
        setVisibility(GONE);
    }

    public void refreshAudio() {
        if (open) renderAndUpload();
    }

    public void shutdown() {
        destroyed = true;
        handler.removeCallbacks(tick);
        try { NativeBridge.setMenuState(false, false); } catch (Throwable ignored) { }
        for (int i = 0; i < thumbs.length; i++) {
            if (thumbs[i] != null) { try { thumbs[i].recycle(); } catch (Throwable ignored) { } thumbs[i] = null; }
        }
        if (menuBitmap != null) { try { menuBitmap.recycle(); } catch (Throwable ignored) { } menuBitmap = null; menuCanvas = null; }
    }

    // ------------------------------------------------------------------ item lookup & activation
    private static boolean withinExpanded(RectF r, float x, float y, float margin) {
        return x >= r.left - margin && x <= r.right + margin && y >= r.top - margin && y <= r.bottom + margin;
    }

    private int itemAt(float x, float y) {
        for (int i = items.size() - 1; i >= 0; i--) {
            if (items.get(i).rect.contains(x, y)) return i;
        }
        // Generous edge targeting for gaze: if the reticle is just outside a small button
        // (+/- steppers, toggles), snap to the nearest item within a few virtual pixels.
        int best = -1;
        float bestD2 = 18f * 18f;
        for (int i = 0; i < items.size(); i++) {
            RectF r = items.get(i).rect;
            float dx = x < r.left ? r.left - x : (x > r.right ? x - r.right : 0f);
            float dy = y < r.top ? r.top - y : (y > r.bottom ? y - r.bottom : 0f);
            float d2 = dx * dx + dy * dy;
            if (d2 < bestD2) { bestD2 = d2; best = i; }
        }
        return best;
    }

    private void activate(Item item) {
        if (item == null) return;
        switch (item.type) {
            case T_CLOSE:
                activity.closeSceneMenu();
                break;
            case T_MODE:
                activity.selectOutputMode(activity.outputMode() == 1 ? 0 : 1);
                break;
            case T_SCENE:
                activity.selectEffectFromMenu(item.value);
                break;
            case T_AUDIO:
                if (item.value == AudioAnalyzer.MODE_FILE) activity.closeSceneMenu();
                activity.setAudioMode(item.value);
                break;
            case T_PAL_PREV:
                activity.prevPalette();
                break;
            case T_PAL_NEXT:
                activity.nextPalette();
                break;
            case T_MOTION:
                activity.toggleSensors();
                break;
            case T_RECENTER:
                recenterGaze();
                break;
            case T_PARAM: {
                float old = activity.params[item.value];
                float next = old + item.delta;
                next = clamp(next, paramMin(item.value), paramMax(item.value));
                if (item.value == 0) next = Math.max(0.05f, next);
                activity.params[item.value] = next;
                activity.applyParams();
                activity.refreshOverlayControls();
                break;
            }
            case T_TOGGLE: {
                activity.params[item.value] = activity.params[item.value] > 0.5f ? 0f : 1f;
                activity.applyParams();
                activity.refreshOverlayControls();
                break;
            }
            default:
                break;
        }
        invalidate();
    }

    private float paramMin(int p) {
        switch (p) {
            case 0: return 0.05f;
            case 1: return 0.0f;
            case 2: return 0.0f;
            case 4: return -1.5f;
            case 8: return 0.0f;
            case 11: return 0.0f;
            default: return 0f;
        }
    }
    private float paramMax(int p) {
        switch (p) {
            case 0: return 2.0f;
            case 1: return 2.0f;
            case 2: return 2.0f;
            case 4: return 1.5f;
            case 8: return 1.0f;
            case 11: return 0.4f;
            default: return 1f;
        }
    }

    // ------------------------------------------------------------------ texture paint + upload
    private static float clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    private static final class Viewport {
        float ox, oy, scale;
    }

    private void renderAndUpload() {
        if (destroyed || menuBitmap == null || menuCanvas == null) return;
        menuCanvas.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR);
        activity.pullStats(stats);
        Viewport vp = new Viewport();
        vp.ox = 0f;
        vp.oy = 0f;
        vp.scale = 1f;
        drawMenu(menuCanvas, vp, activity.outputMode() == 1, 0);
        NativeBridge.setMenuTexture(menuBitmap);
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (!open) return false;
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
            float w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
            boolean hit = activity.pickMenu(event.getX() / w, event.getY() / h, pickBuf);
            if (hit) {
                int idx = itemAt(pickBuf[0], pickBuf[1]);
                if (idx >= 0) activate(items.get(idx));
            } else {
                // Tapping outside the panel re-centres it in front of the current view.
                recenterGaze();
            }
        }
        return true;
    }

    private void drawMenu(Canvas c, Viewport vp, boolean vr, int eye) {
        c.save();
        c.translate(vp.ox, vp.oy);
        c.scale(vp.scale, vp.scale);

        // Panel shell
        fill.setColor(COL_PANEL);
        c.drawRoundRect(panelRect, 18, 18, fill);
        stroke.setStyle(Paint.Style.STROKE);
        stroke.setStrokeWidth(1.5f);
        stroke.setColor(COL_BORDER);
        c.drawRoundRect(panelRect, 18, 18, stroke);

        // Header
        text(c, "AMAZING // 3D SCENE MENU", 24, 28, 17.5f, COL_ACCENT, tfMono, Paint.Align.LEFT);
        String subtitle;
        if (!vr) subtitle = "TAP A SCENE THUMBNAIL · ADJUST SETTINGS LIVE";
        else if (!gazeAvailable) subtitle = "NO HEAD TRACKING · TOUCH TO SELECT";
        else if (hitOnPanel) subtitle = "LOOK AT A CARD OR SETTING · HOLD ~1.1 s TO SELECT";
        else subtitle = "LOOK AROUND TO PUT THE RETICLE ON THE 3D MENU";

        text(c, subtitle, 24, 44, 9.2f, COL_MUTED, tfMonoReg, Paint.Align.LEFT);
        // Header buttons: recenter (gaze), mode toggle (VR / FLAT) and close
        Item recenterItem = itemOfType(T_RECENTER);
        Item closeItem = itemOfType(T_CLOSE);
        Item modeItem = itemOfType(T_MODE);
        if (recenterItem != null && vr) {
            boolean rHover = hovered >= 0 && items.get(hovered) == recenterItem;
            drawButton(c, recenterItem.rect, "RECENTER", COL_BTN, rHover, false, 7.8f);
        }
        if (modeItem != null) {
            boolean mHover = vr && hovered >= 0 && items.get(hovered) == modeItem;
            drawButton(c, modeItem.rect, activity.outputMode() == 1 ? "FLAT" : "VR", COL_BTN, mHover, false, 9.2f);
        }
        if (closeItem != null) {
            boolean closeHover = vr && hovered >= 0 && items.get(hovered) == closeItem;
            drawButton(c, closeItem.rect, "CLOSE ×", COL_BTN_HOVER, closeHover, false, 9.4f);
        }
        if (vr) {
            text(c, hitOnPanel ? "3D PANEL · TRACKING" : "3D PANEL · AIM TO FOCUS",
                    523, 27, 7.4f, COL_DIM, tfMonoReg, Paint.Align.RIGHT);
        }

        // Scene cards
        int current = activity.currentEffect();
        for (Item item : items) {
            if (item.type != T_SCENE) continue;
            int i = item.value;
            boolean selected = i == current;
            boolean hover = vr && hovered >= 0 && items.get(hovered) == item;
            drawSceneCard(c, item.rect, i, selected, hover);
        }

        // Settings panel
        fill.setColor(0xB8101630);
        c.drawRoundRect(settingsRect, 14, 14, fill);
        stroke.setColor(0x883A4688);
        stroke.setStrokeWidth(1f);
        c.drawRoundRect(settingsRect, 14, 14, stroke);

        // Audio + palette + motion row
        AudioAnalyzer audio = activity.audioAnalyzer();
        int audioMode = audio != null ? audio.getMode() : AudioAnalyzer.MODE_OFF;
        text(c, "AUDIO", 36, 425, 9.5f, COL_MUTED, tfMono, Paint.Align.LEFT);
        String[] audioLabels = {"SYNTH", "MIC", "FILE…"};
        int[] audioModes = {AudioAnalyzer.MODE_OFF, AudioAnalyzer.MODE_MIC, AudioAnalyzer.MODE_FILE};
        for (int a = 0; a < 3; a++) {
            Item it = itemOfTypeValue(T_AUDIO, audioModes[a]);
            if (it == null) continue;
            boolean active = audioMode == audioModes[a];
            boolean hover = vr && hovered >= 0 && items.get(hovered) == it;
            drawButton(c, it.rect, audioLabels[a], active ? COL_ACCENT : COL_BTN, hover, active, 8.7f);
        }
        Item prev = itemOfType(T_PAL_PREV), next = itemOfType(T_PAL_NEXT);
        if (prev != null) drawButton(c, prev.rect, "◀", COL_BTN, vr && hovered >= 0 && items.get(hovered) == prev, false, 9.5f);
        if (next != null) drawButton(c, next.rect, "▶", COL_BTN, vr && hovered >= 0 && items.get(hovered) == next, false, 9.5f);
        int pal = Math.max(0, Math.min(ControlOverlay.PALETTE_NAMES.length - 1, Math.round(stats[12])));
        boolean autoPal = activity.params[9] > 0.5f;
        text(c, ControlOverlay.PALETTE_NAMES[pal] + (autoPal ? " ↻" : ""), 534, 425, 9.0f, COL_GOLD, tfMono, Paint.Align.CENTER);
        text(c, "COLOR STORY", 534, 414, 6.9f, COL_DIM, tfMonoReg, Paint.Align.CENTER);
        Item motion = itemOfType(T_MOTION);
        if (motion != null) {
            boolean on = activity.params[10] > 0.5f;
            drawButton(c, motion.rect, on ? "MOTION ON" : "MOTION OFF", on ? COL_ACCENT : COL_BTN,
                    vr && hovered >= 0 && items.get(hovered) == motion, on, 7.8f);
        }

        // Stepper controls
        String[] names = {"TIME DILATION", "MOTION", "BLOOM", "EXPOSURE", "FADER", "LENS K"};
        for (Item it : items) {
            if (it.type != T_PARAM) continue;
            // Draw label/value once per pair (on the plus button); minus & plus buttons individually.
            boolean isPlus = it.delta > 0f;
            if (isPlus) {
                int p = it.value;
                int row = stepperRow(p);
                int col = stepperCol(p);
                float x = col == 0 ? 36f : 414f;
                float y = 446f + row * 40f;
                String label = names[row + col * 3];
                text(c, label, x + 4, y + 20, 9.6f, COL_MUTED, tfMono, Paint.Align.LEFT);
                text(c, formatParam(p), x + 266, y + 21, 11.8f, COL_ACCENT, tfMono, Paint.Align.CENTER);
                Item minus = paramItem(p, -1f);
                boolean mHover = vr && hovered >= 0 && items.get(hovered) == minus;
                boolean pHover = vr && hovered >= 0 && items.get(hovered) == it;
                if (minus != null) drawButton(c, minus.rect, "−", COL_BTN, mHover, false, 14f);
                drawButton(c, it.rect, "+", COL_BTN, pHover, false, 15f);
            }
        }

        // Toggles
        String[] toggleNames = {"MIRROR", "DEPTH", "LUT", "AUTO PAL", "FADE WHITE"};
        int[] toggleParams = {5, 6, 7, 9, 15};
        for (int t = 0; t < toggleParams.length; t++) {
            Item it = itemOfTypeValue(T_TOGGLE, toggleParams[t]);
            if (it == null) continue;
            boolean on = activity.params[toggleParams[t]] > 0.5f;
            boolean hover = vr && hovered >= 0 && items.get(hovered) == it;
            drawButton(c, it.rect, toggleNames[t], on ? COL_ACCENT : COL_BTN, hover, on, 9.0f);
        }

        // Audio status + footer
        boolean audioOn = stats[21] > 0.5f;
        String audioLine = String.format(Locale.US, "AUDIO %s%s  LVL %.2f  BASS %.2f  MID %.2f  HIGH %.2f  BEAT %.2f",
                audio != null ? audio.modeLabel() : "SYNTH", audioOn ? " ●" : " ○",
                audioOn ? stats[16] : 0f, audioOn ? stats[17] : 0f, audioOn ? stats[18] : 0f,
                audioOn ? stats[19] : 0f, audioOn ? stats[20] : 0f);
        text(c, audioLine, 36, 634, 9.9f, audioOn ? COL_GOLD : COL_MUTED, tfMono, Paint.Align.LEFT);
        String detail = activity.audioDetail();
        if (detail != null && !detail.isEmpty() && !detail.equals("synthetic clock")) {
            text(c, "SOURCE: " + detail, 36, 651, 8.3f, COL_MUTED, tfMonoReg, Paint.Align.LEFT);
        } else {
            text(c, "MIC = microphone FFT  ·  FILE = pick any music file (MediaPlayer + Visualizer FFT)",
                    36, 651, 7.8f, COL_MUTED, tfMonoReg, Paint.Align.LEFT);
        }
        String hint = !vr ? "17 SCENES · 10 FRONTIERS · TAP A CARD TO SWITCH · TAP CLOSE × TO RETURN"
                : (gazeAvailable
                   ? "17 SCENES · 3D PANEL FIXED IN SPACE · LOOK TO AIM · HOLD ~1.1 s · TAP OUTSIDE OR RECENTER TO RESET VIEW"
                   : "17 SCENES · NO HEAD TRACKING ON THIS DEVICE · TAP CARDS AND SETTINGS");
        text(c, hint, 36, 676, 8.0f, COL_DIM, tfMonoReg, Paint.Align.LEFT);

        // Gaze reticle + dwell ring painted into the panel texture (so it is part of the 3D plane).
        if (vr && gazeAvailable && hitOnPanel) {
            float cx = hitX, cy = hitY;
            stroke.setStyle(Paint.Style.STROKE);
            stroke.setStrokeWidth(2.8f);
            stroke.setColor(0xFF42F5E6);
            c.drawCircle(cx, cy, 16f, stroke);
            stroke.setColor(0x88FFFFFF);
            stroke.setStrokeWidth(1.5f);
            c.drawCircle(cx, cy, 7f, stroke);
            fill.setColor(COL_ACCENT);
            c.drawCircle(cx, cy, 2.8f, fill);
            if (dwellProgress > 0f) {
                stroke.setColor(COL_GOLD);
                stroke.setStrokeWidth(4.2f);
                RectF arc = new RectF(cx - 21f, cy - 21f, cx + 21f, cy + 21f);
                c.drawArc(arc, -90f, 360f * dwellProgress, false, stroke);
            }
            if (hovered >= 0 && hovered < items.size() && dwellProgress > 0f) {
                RectF hr = items.get(hovered).rect;
                fill.setColor(0xAAFFC857);
                c.drawRoundRect(new RectF(hr.left + 4, hr.bottom - 4, hr.left + 8 + (hr.width() - 8) * dwellProgress, hr.bottom - 1), 2, 2, fill);
            }
        }
        c.restore();
    }

    private int stepperRow(int p) {
        switch (p) { case 0: case 4: return 0; case 1: case 8: return 1; default: return 2; }
    }
    private int stepperCol(int p) {
        return (p == 4 || p == 8 || p == 11) ? 1 : 0;
    }
    private Item paramItem(int param, float sign) {
        for (Item it : items) {
            if (it.type == T_PARAM && it.value == param && ((sign > 0 && it.delta > 0) || (sign < 0 && it.delta < 0))) return it;
        }
        return null;
    }
    private Item itemOfType(int type) {
        for (Item it : items) if (it.type == type) return it;
        return null;
    }
    private Item itemOfTypeValue(int type, int value) {
        for (Item it : items) if (it.type == type && it.value == value) return it;
        return null;
    }

    private String formatParam(int p) {
        float v = activity.params[p];
        switch (p) {
            case 0: return String.format(Locale.US, "%.2f×", v);
            case 4: return String.format(Locale.US, "%+.2f EV", v);
            case 8: return String.format(Locale.US, "%d%%", Math.round(v * 100f));
            case 11: return String.format(Locale.US, "%.2f", v);
            default: return String.format(Locale.US, "%.2f", v);
        }
    }

    private void drawSceneCard(Canvas c, RectF r, int index, boolean selected, boolean hover) {
        // Card background
        fill.setColor(selected ? 0xEE123640 : (hover ? COL_BTN_HOVER : 0xDD121830));
        c.drawRoundRect(r, 10, 10, fill);
        stroke.setStyle(Paint.Style.STROKE);
        stroke.setStrokeWidth(selected ? 2.2f : 1.1f);
        stroke.setColor(selected ? COL_ACCENT : (hover ? COL_GOLD : 0x883A4688));
        c.drawRoundRect(r, 10, 10, stroke);

        float left = r.left + 3f, top = r.top + 3f, right = r.right - 3f;
        float thumbH = 58f;
        RectF tr = new RectF(left, top, right, top + thumbH);
        Bitmap bmp = index < thumbs.length ? thumbs[index] : null;
        if (bmp != null) {
            clipPath.reset();
            clipPath.addRoundRect(tr, 7, 7, Path.Direction.CW);
            c.save();
            c.clipPath(clipPath);
            float bw = bmp.getWidth(), bh = bmp.getHeight();
            float sc = Math.max(tr.width() / bw, tr.height() / bh);
            float dw = bw * sc, dh = bh * sc;
            Rect src = new Rect(0, 0, (int) bw, (int) bh);
            RectF dst = new RectF(tr.centerX() - dw * 0.5f, tr.centerY() - dh * 0.5f, tr.centerX() + dw * 0.5f, tr.centerY() + dh * 0.5f);
            c.drawBitmap(bmp, src, dst, bmpPaint);
            c.restore();
        } else {
            fill.setColor(0xFF101A36);
            c.drawRoundRect(tr, 7, 7, fill);
            text(c, String.format(Locale.US, "%02d", index + 1), tr.centerX(), tr.centerY() + 5, 16f, COL_DIM, tfHead, Paint.Align.CENTER);
        }
        // Scene number chip on thumbnail
        fill.setColor(0xCC060A18);
        c.drawRoundRect(new RectF(tr.left + 4, tr.top + 4, tr.left + 24, tr.top + 16), 4, 4, fill);
        text(c, String.format(Locale.US, "%02d", index + 1), tr.left + 14, tr.top + 13, 7.8f, selected ? COL_ACCENT : COL_GOLD, tfMono, Paint.Align.CENTER);
        // Name
        text(c, ControlOverlay.EFFECT_NAMES[index], r.centerX(), r.bottom - 3.5f, 8.3f, selected ? COL_TEXT : COL_MUTED, tfMono, Paint.Align.CENTER);
    }

    private void drawButton(Canvas c, RectF r, String label, int baseColor, boolean hover, boolean active, float textSize) {
        fill.setColor(hover ? COL_BTN_HOVER : baseColor);
        c.drawRoundRect(r, 7, 7, fill);
        stroke.setStyle(Paint.Style.STROKE);
        stroke.setStrokeWidth(hover ? 1.8f : 1f);
        stroke.setColor(hover ? COL_GOLD : (active ? COL_ACCENT : COL_BORDER));
        c.drawRoundRect(r, 7, 7, stroke);
        int color = active ? COL_ACCENT_DARK : (hover ? COL_GOLD : COL_TEXT);
        text(c, label, r.centerX(), r.centerY() + textSize * 0.36f, textSize, color, tfBold, Paint.Align.CENTER);
    }

    private void text(Canvas c, String s, float x, float y, float size, int color, Typeface tf, Paint.Align align) {
        textPaint.setTextSize(size);
        textPaint.setColor(color);
        textPaint.setTypeface(tf);
        textPaint.setTextAlign(align);
        c.drawText(s, x, y, textPaint);
    }
}
