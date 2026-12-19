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
 * Interactive scene menu with thumbnails and live settings:
 *  - flat mode: touch-driven overlay;
 *  - stereo VR mode: rendered once per eye with a head-tracked gaze cursor and dwell selection
 *    (look at a card/button for ~1.1 s to activate), with touch as fallback.
 */
public final class SceneMenuOverlay extends View {
    private static final float VW = 800f, VH = 720f;
    private static final long DWELL_MS = 1100L;
    private static final long LOCKOUT_MS = 650L;
    private static final float GAZE_YAW_DEG = 32f;      // head yaw mapped across the whole menu width
    private static final float GAZE_PITCH_DEG = 22f;    // head pitch mapped across the whole menu height
    private static final float GAZE_MARGIN = 4f;        // overscan so header buttons stay reachable
    private static final float FOCUS_HYSTERESIS = 8f;   // keeps focus stable on small buttons
    private static final long CLAMP_RECENTER_MS = 1400L;
    private static final int MESH_COLS = 32, MESH_ROWS = 28;
    private static final int MENU_BMP_H = 800;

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
    private final RectF gridRect = new RectF(24, 56, 776, 392);
    private final RectF settingsRect = new RectF(24, 396, 776, 686);

    private boolean open = false;
    private int hovered = -1;
    private int touchHovered = -1;
    private long hoverStartMs = 0L;
    private long lockoutUntilMs = 0L;
    private float dwellProgress = 0f;

    // Gaze state (stereo VR)
    private volatile boolean gazeAvailable = true;
    private volatile boolean hasGaze = false;
    private volatile float gazeTargetX = VW * 0.5f, gazeTargetY = VH * 0.5f;
    private float gazeX = VW * 0.5f, gazeY = VH * 0.5f;
    private float[] refRight, refUp, refFwd;
    private volatile float[] lastRight, lastUp, lastFwd; // latest head basis (kept even while the menu is closed)
    private boolean hasGazeRef = false;
    private float lastYawDeg = 0f, lastPitchDeg = 0f;
    private volatile long gazeClampedSinceMs = 0L;

    // VR menu rendering: drawn to an offscreen bitmap, then mesh-warped per eye with the same
    // barrel pre-distortion as the Vulkan scene so the menu is sharp, geometrically aligned and
    // actually focusable through phone-HMD lenses.
    private Bitmap menuBitmap;
    private Canvas menuCanvas;
    private float[] warpDest;
    private float[] meshVerts;
    private int meshW = 0, meshH = 0;
    private float meshAspect = 0f, meshK = Float.NaN;
    private final Paint dimPaint = new Paint();
    private final Paint meshPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);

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
            if (vr && gazeAvailable && hasGaze && hasGazeRef) {
                float k = 0.30f;
                gazeX += (gazeTargetX - gazeX) * k;
                gazeY += (gazeTargetY - gazeY) * k;
                long now = System.currentTimeMillis();
                int idx = itemAt(gazeX, gazeY);
                // Hysteresis: keep the focused item while the reticle is only slightly outside it
                // (or jittering onto a neighbouring small button) so the dwell timer can finish.
                if (hovered >= 0 && hovered < items.size() && idx != hovered &&
                        withinExpanded(items.get(hovered).rect, gazeX, gazeY, FOCUS_HYSTERESIS)) {
                    idx = hovered;
                }
                // If the gaze stays clamped at the edge of the menu over empty space (for example
                // because the phone moved after the menu opened), re-centre the reference pose.
                long clampedSince = gazeClampedSinceMs;
                if (clampedSince != 0L && now - clampedSince >= CLAMP_RECENTER_MS && idx < 0) {
                    recenterGaze();
                    invalidate();
                    handler.postDelayed(this, 33);
                    return;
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
                hovered = touchHovered;
                dwellProgress = 0f;
                hoverStartMs = 0L;
            }
            invalidate();
            handler.postDelayed(this, 33);
        }
    };

    public SceneMenuOverlay(Context context, MainActivity activity) {
        super(context);
        this.activity = activity;
        setVisibility(GONE);
        setClickable(true);
        setFocusable(true);
        dimPaint.setColor(0xC4050714);
        meshPaint.setFilterBitmap(true);
        meshPaint.setAntiAlias(true);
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
            if (!destroyed) postInvalidate();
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
        hovered = -1; touchHovered = -1; hoverStartMs = 0L; dwellProgress = 0f; lockoutUntilMs = 0L;
        gazeX = gazeTargetX = VW * 0.5f;
        gazeY = gazeTargetY = VH * 0.5f;
        hasGaze = false;
        hasGazeRef = false;
        gazeClampedSinceMs = 0L;
        lastYawDeg = 0f; lastPitchDeg = 0f;
        // Anchor the menu to the most recent head pose immediately so the reticle is live even
        // before the next sensor sample arrives.
        if (gazeAvailable && lastRight != null) {
            refRight = lastRight; refUp = lastUp; refFwd = lastFwd;
            hasGazeRef = true;
            hasGaze = true;
        }
        setVisibility(VISIBLE);
        invalidate();
        handler.removeCallbacks(tick);
        handler.post(tick);
    }

    /** Enables/disables head-tracked gaze (e.g. when the device has no rotation-vector sensor). */
    public void setGazeAvailable(boolean available) {
        gazeAvailable = available;
        if (!available) {
            hasGaze = false;
            hasGazeRef = false;
            hovered = touchHovered;
            hoverStartMs = 0L;
            dwellProgress = 0f;
            gazeClampedSinceMs = 0L;
        }
        if (open) invalidate();
    }

    /** Re-anchors the gaze reference pose to the current head orientation (reticle returns to centre). */
    public void recenterGaze() {
        hasGazeRef = false;
        hasGaze = false;
        gazeClampedSinceMs = 0L;
        gazeX = gazeTargetX = VW * 0.5f;
        gazeY = gazeTargetY = VH * 0.5f;
        hovered = -1;
        hoverStartMs = 0L;
        dwellProgress = 0f;
        lockoutUntilMs = 0L;
        lastYawDeg = 0f;
        lastPitchDeg = 0f;
        if (gazeAvailable && lastRight != null) {
            refRight = lastRight; refUp = lastUp; refFwd = lastFwd;
            hasGazeRef = true;
            hasGaze = true;
        }
        invalidate();
    }

    public void close() {
        if (!open) {
            setVisibility(GONE);
            return;
        }
        open = false;
        hovered = -1; touchHovered = -1; dwellProgress = 0f;
        handler.removeCallbacks(tick);
        hasGaze = false; hasGazeRef = false; gazeClampedSinceMs = 0L;
        setVisibility(GONE);
    }

    public void refreshAudio() {
        if (open) invalidate();
    }

    public void shutdown() {
        destroyed = true;
        handler.removeCallbacks(tick);
        for (int i = 0; i < thumbs.length; i++) {
            if (thumbs[i] != null) { try { thumbs[i].recycle(); } catch (Throwable ignored) { } thumbs[i] = null; }
        }
        if (menuBitmap != null) { try { menuBitmap.recycle(); } catch (Throwable ignored) { } menuBitmap = null; menuCanvas = null; }
    }

    // ------------------------------------------------------------------ gaze math
    /** Feed a screen-remapped rotation matrix (columns = screen axes in world space). */
    public void onRotation(float[] rot) {
        if (rot == null || rot.length < 9) return;
        float[] c0 = {rot[0], rot[3], rot[6]};
        float[] c1 = {rot[1], rot[4], rot[7]};
        float[] right = normalize(c0);
        float d = dot(c1, right);
        float[] up = normalize(new float[]{c1[0] - right[0] * d, c1[1] - right[1] * d, c1[2] - right[2] * d});
        float[] fwd = normalize(cross(up, right));
        up = normalize(cross(right, fwd));
        lastRight = right; lastUp = up; lastFwd = fwd;
        if (!open || activity.outputMode() != 1 || !gazeAvailable) return;
        if (!hasGazeRef) {
            refRight = lastRight; refUp = lastUp; refFwd = lastFwd;
            hasGazeRef = true;
            lastYawDeg = 0f; lastPitchDeg = 0f;
            gazeTargetX = VW * 0.5f; gazeTargetY = VH * 0.5f;
            hasGaze = true;
            return;
        }
        float yf = dot(fwd, refFwd);
        float yaw = (float) Math.toDegrees(Math.atan2(dot(fwd, refRight), yf));
        float pitch = (float) Math.toDegrees(Math.asin(clamp(dot(fwd, refUp), -1f, 1f)));
        lastYawDeg = yaw; lastPitchDeg = pitch;
        float nx = clamp(yaw / GAZE_YAW_DEG, -1f, 1f);
        float ny = clamp(pitch / GAZE_PITCH_DEG, -1f, 1f);
        // Cover the complete panel, including the header buttons (FLAT / RECENTER / CLOSE).
        gazeTargetX = VW * 0.5f + nx * (VW * 0.5f - GAZE_MARGIN);
        gazeTargetY = VH * 0.5f - ny * (VH * 0.5f - GAZE_MARGIN);
        boolean clamped = Math.abs(nx) >= 0.999f || Math.abs(ny) >= 0.999f;
        if (clamped) {
            if (gazeClampedSinceMs == 0L) gazeClampedSinceMs = System.currentTimeMillis();
        } else {
            gazeClampedSinceMs = 0L;
        }
        hasGaze = true;
    }

    private static float[] normalize(float[] v) {
        float len = (float) Math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (len < 1e-6f) return new float[]{1, 0, 0};
        return new float[]{v[0] / len, v[1] / len, v[2] / len};
    }
    private static float dot(float[] a, float[] b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
    private static float[] cross(float[] a, float[] b) {
        return new float[]{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    }
    private static float clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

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

    // ------------------------------------------------------------------ touch
    private static final class Viewport {
        float ox, oy, scale, regionX, regionW;
    }

    private Viewport viewportForPoint(float sx, float sy) {
        boolean vr = activity.outputMode() == 1;
        Viewport vp = new Viewport();
        float w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        if (vr) {
            int eye = sx < w * 0.5f ? 0 : 1;
            vp.regionX = eye * w * 0.5f;
            vp.regionW = w * 0.5f;
            vp.scale = Math.min(vp.regionW / VW, h / VH);
            vp.ox = vp.regionX + (vp.regionW - VW * vp.scale) * 0.5f;
            vp.oy = (h - VH * vp.scale) * 0.5f;
        } else {
            vp.regionX = 0; vp.regionW = w;
            vp.scale = Math.min(w / VW, h / VH);
            vp.ox = (w - VW * vp.scale) * 0.5f;
            vp.oy = (h - VH * vp.scale) * 0.5f;
        }
        return vp;
    }

    // ------------------------------------------------------------------ lens warp (matches shaders/post.frag vrWarp)
    private static void vrWarp(float lx, float ly, float aspect, float k, float[] out) {
        float cx = (lx - 0.5f) * 2f * aspect, cy = (ly - 0.5f) * 2f;
        float r2 = cx * cx + cy * cy;
        float f = 1f + k * r2 + 0.30f * k * k * r2 * r2;
        out[0] = (cx * f) / (2f * aspect) + 0.5f;
        out[1] = (cy * f) / 2f + 0.5f;
    }

    private static void invVrWarp(float u, float v, float aspect, float k, float[] out) {
        float sx = (u - 0.5f) * 2f * aspect, sy = (v - 0.5f) * 2f;
        float px = sx, py = sy;
        for (int i = 0; i < 7; i++) {
            float r2 = px * px + py * py;
            float f = 1f + k * r2 + 0.30f * k * k * r2 * r2;
            px = sx / f;
            py = sy / f;
        }
        out[0] = px / (2f * aspect) + 0.5f;
        out[1] = py / 2f + 0.5f;
    }

    private float[] touchToVirtual(float sx, float sy) {
        float w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        boolean vr = activity.outputMode() == 1;
        float vx, vy;
        if (vr) {
            float eyeW = w * 0.5f, eyeH = h;
            int eye = sx < eyeW ? 0 : 1;
            float localX = (sx - eye * eyeW) / eyeW;
            float localY = sy / eyeH;
            float aspect = eyeW / Math.max(1f, eyeH);
            float k = clamp(activity.params[11], 0f, 0.45f);
            ensureMenuBitmap(aspect);
            float[] src = new float[2];
            vrWarp(localX, localY, aspect, k, src);
            float scale = Math.min(meshW / VW, meshH / VH);
            float ox = (meshW - VW * scale) * 0.5f, oy = (meshH - VH * scale) * 0.5f;
            vx = (src[0] * meshW - ox) / scale;
            vy = (src[1] * meshH - oy) / scale;
        } else {
            Viewport vp = viewportForPoint(sx, sy);
            vx = (sx - vp.ox) / vp.scale;
            vy = (sy - vp.oy) / vp.scale;
        }
        return new float[]{vx, vy};
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (!open) return false;
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
            float[] p = touchToVirtual(event.getX(), event.getY());
            int idx = itemAt(p[0], p[1]);
            if (idx >= 0) activate(items.get(idx));
            return true;
        }
        return true;
    }

    // ------------------------------------------------------------------ draw
    private void ensureMenuBitmap(float aspect) {
        int th = MENU_BMP_H;
        int tw = Math.max(600, Math.round(th * aspect));
        if (menuBitmap == null || meshW != tw || meshH != th) {
            if (menuBitmap != null) { try { menuBitmap.recycle(); } catch (Throwable ignored) { } }
            menuBitmap = Bitmap.createBitmap(tw, th, Bitmap.Config.ARGB_8888);
            menuCanvas = new Canvas(menuBitmap);
            meshW = tw;
            meshH = th;
            meshAspect = 0f;
            meshK = Float.NaN;
        }
    }

    private void ensureMesh(float aspect, float k, float eyeW, float eyeH) {
        if (meshVerts != null && Math.abs(aspect - meshAspect) < 1e-4f && Math.abs(k - meshK) < 1e-4f) return;
        float[] verts = new float[(MESH_COLS + 1) * (MESH_ROWS + 1) * 2];
        if (warpDest == null) warpDest = new float[2];
        int p = 0;
        for (int j = 0; j <= MESH_ROWS; j++) {
            float v = j / (float) MESH_ROWS;
            for (int i = 0; i <= MESH_COLS; i++) {
                float u = i / (float) MESH_COLS;
                invVrWarp(u, v, aspect, k, warpDest);
                verts[p++] = warpDest[0] * eyeW;
                verts[p++] = warpDest[1] * eyeH;
            }
        }
        meshVerts = verts;
        meshAspect = aspect;
        meshK = k;
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (!open) return;
        boolean vr = activity.outputMode() == 1;
        float w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        activity.pullStats(stats);
        if (vr) {
            float eyeW = w * 0.5f, eyeH = h;
            float aspect = eyeW / eyeH;
            float k = clamp(activity.params[11], 0f, 0.45f);
            ensureMenuBitmap(aspect);
            menuCanvas.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR);
            Viewport bvp = new Viewport();
            bvp.regionW = meshW;
            bvp.scale = Math.min(meshW / VW, meshH / VH);
            bvp.ox = (meshW - VW * bvp.scale) * 0.5f;
            bvp.oy = (meshH - VH * bvp.scale) * 0.5f;
            drawMenu(menuCanvas, bvp, true, 0);
            canvas.drawRect(0, 0, w, h, dimPaint);
            ensureMesh(aspect, k, eyeW, eyeH);
            for (int eye = 0; eye < 2; eye++) {
                canvas.save();
                canvas.clipRect(eye * eyeW, 0f, (eye + 1) * eyeW, h);
                canvas.translate(eye * eyeW, 0f);
                canvas.drawBitmapMesh(menuBitmap, MESH_COLS, MESH_ROWS, meshVerts, 0, null, 0, meshPaint);
                canvas.restore();
            }
        } else {
            canvas.drawRect(0, 0, w, h, dimPaint);
            Viewport vp = viewportForPoint(0, 0);
            drawMenu(canvas, vp, false, 0);
        }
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
        text(c, "AMAZING // SCENE MENU", 24, 28, 17.5f, COL_ACCENT, tfMono, Paint.Align.LEFT);
        String subtitle = !vr ? "TAP A SCENE THUMBNAIL · ADJUST SETTINGS LIVE"
                : (gazeAvailable ? "LOOK AT A CARD OR SETTING · HOLD ~1.1 s TO SELECT"
                                 : "NO HEAD TRACKING · TOUCH TO SELECT");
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
        if (vr && gazeAvailable && hasGazeRef) {
            text(c, String.format(Locale.US, "GAZE YAW %+03.0f° PIT %+03.0f°", lastYawDeg, lastPitchDeg),
                    523, 27, 7.6f, COL_DIM, tfMonoReg, Paint.Align.RIGHT);
        }

        // Scene cards
        int current = activity.currentEffect();
        for (Item item : items) {
            if (item.type != T_SCENE) continue;
            int i = item.value;
            boolean selected = i == current;
            boolean hover = (vr && hovered >= 0 && items.get(hovered) == item) || i == touchHovered;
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
                : (gazeAvailable ? "17 SCENES · LOOK TO AIM · HOLD ~1.1 s · RECENTER IF RETICLE DRIFTS · TOUCH ALSO WORKS"
                                 : "17 SCENES · NO HEAD TRACKING ON THIS DEVICE · TAP CARDS AND SETTINGS");
        text(c, hint, 36, 676, 8.3f, COL_DIM, tfMonoReg, Paint.Align.LEFT);

        // Gaze cursor + dwell ring (VR). The cursor is drawn into the menu bitmap, so it receives
        // the same barrel pre-distortion as the controls it points at.
        if (vr && gazeAvailable && hasGaze) {
            float cx = gazeX;
            stroke.setStyle(Paint.Style.STROKE);
            stroke.setStrokeWidth(2.6f);
            stroke.setColor(0xFF42F5E6);
            c.drawCircle(cx, gazeY, 15f, stroke);
            stroke.setColor(0x88FFFFFF);
            stroke.setStrokeWidth(1.4f);
            c.drawCircle(cx, gazeY, 6f, stroke);
            fill.setColor(COL_ACCENT);
            c.drawCircle(cx, gazeY, 2.6f, fill);
            if (dwellProgress > 0f) {
                stroke.setColor(COL_GOLD);
                stroke.setStrokeWidth(4f);
                RectF arc = new RectF(cx - 20f, gazeY - 20f, cx + 20f, gazeY + 20f);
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
