package com.amazingvr.app;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;

import java.util.Locale;

/**
 * Programmatic control surface drawn above the Vulkan surface:
 * effect carousel, output modes (Flat / stereo VR / 360 equirect / fulldome),
 * live sensor + energy HUD, and a collapsible controls drawer for every modulation
 * and post-process parameter.
 */
public final class ControlOverlay extends FrameLayout {
    public static final String[] EFFECT_NAMES = {
            "LOTUS MANDALA", "HELIX SPIRALS", "FLOWING RIBBONS", "SWARM VORTEX", "PARTICLE FIELDS",
            "ZOME PORTALS", "ALCHEMY PULSE", "CHROMATIC BREATH", "TURING BLOOM", "CYMATIC COROLLA",
            "LUMEN ROOTS", "MYCELIAL CHOIR", "PRISM SPLAT BLOSSOM", "EINSTEIN COROLLA", "PARALLAX ZOME",
            "DREAMWEAVE", "AURORA MYCELIUM"
    };
    public static final String[] EFFECT_GROUPS = {
            "CORE · MESH PARTICLES", "CORE · SPIRALS & TRAILS", "CORE · PATTERN BRUSH", "CORE · GPU SPRITES",
            "CORE · AMBIENT FIELDS", "CORE · SPHERICAL WINDOWS", "CORE · ENERGY & LFO",
            "FRONTIER G.1 · CHROMOFLUID", "FRONTIER G.2 · REACTION–DIFFUSION", "FRONTIER G.3 · CHLADNI PLATE",
            "FRONTIER G.4 · SPACE COLONISATION", "FRONTIER G.5 · PHYSARUM NETWORK", "FRONTIER G.6 · GAUSSIAN SPLATS",
            "FRONTIER G.7 · GRAVITATIONAL LENS", "FRONTIER G.8 · LIGHT FIELD", "FRONTIER G.9 · STYLE RELAXATION",
            "FRONTIER G.10 · CAPSTONE SUPER-BRUSH"
    };
    public static final String[] EFFECT_DESCRIPTIONS = {
            "Unfolding mesh lotus, Color Story palette, ribbons & masked GPU sprites",
            "Double-helix petals, crystals and coiled vector-field swarms",
            "Three X-tiling RGB=XYZ pattern layers remapped through a Color Story",
            "Twin vector-field vortices with bridge stream and 1-bit masked sprites",
            "Near/mid-field elemental particles, orbs, crystals and drifting petals",
            "Layered Zome backdrop with hexagonal windows into five other worlds",
            "Heat / Mass / Flow / Light buffers drive beat-locked elemental geometry",
            "Curl-noise chromofluid: four dye jets folded by stream-function noise + vortices",
            "Gray–Scott reaction–diffusion grown live and mapped onto 35 embossed petals",
            "Chladni nodal modes (1,5) (2,5) (3,6) with settling palette-coloured grains",
            "Incremental space-colonisation light tree with blossoms and pollen",
            "18,000 Physarum agents lay a glowing transport network between four voices",
            "Depth-sorted anisotropic Gaussian splats composited as luminous paint",
            "Point-mass lensing of a painted mandala sky with photon ring and dispersion",
            "Sheared depth layers, refocused foreground bokeh and an 8-view light-field strip",
            "Procedural style relaxation: swirl warp, jewel palette transfer and ornaments",
            "Ink, RD aura, cymatic stage, Physarum veins, light tree and pulse dust in one scene"
    };
    public static final String[] PALETTE_NAMES = {
            "SOLAR LOTUS", "DEEP AURORA", "CORAL GARDEN", "OCEANIC PORTAL", "VIOLET HALO", "FIRE ALCHEMY",
            "EMERALD CANOPY", "JEWEL DREAM", "ROSE NEBULA", "ELECTRIC PRISM", "SAKURA DUSK", "CYAN BLOOM"
    };
    public static final String[] MODE_NAMES = {"FLAT", "VR", "360°", "DOME"};
    private static final String[] LUT_NAMES = {"JEWEL", "EMBER", "GLACIER"};
    private static final int[][] MIRROR_PRESETS = {{2, 2}, {4, 2}, {3, 1}, {1, 3}};

    private static final int COL_TEXT = 0xFFF3F0FF;
    private static final int COL_MUTED = 0xFFA9B6D8;
    private static final int COL_ACCENT = 0xFF42F5E6;
    private static final int COL_ACCENT_DARK = 0xFF06131A;
    private static final int COL_GOLD = 0xFFFFC857;
    private static final int COL_PINK = 0xFFFF5CB8;

    private final MainActivity activity;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final float[] stats = new float[24];
    private final float dm;
    private final Typeface tfHead = Typeface.create("sans-serif-condensed", Typeface.BOLD);
    private final Typeface tfBold = Typeface.create("sans-serif", Typeface.BOLD);
    private final Typeface tfMono = Typeface.create("monospace", Typeface.BOLD);
    private final Typeface tfMonoReg = Typeface.create("monospace", Typeface.NORMAL);

    private View uiLayer;
    private LinearLayout topLayer;
    private LinearLayout bottomLayer;
    private TextView tvEffectName, tvEffectGroup, tvEffectDesc;
    private TextView[] chipViews = new TextView[ControlOverlay.EFFECT_NAMES.length];
    private HorizontalScrollView chipScroll;
    private LinearLayout chipRow;
    private final TextView[] modeButtons = new TextView[4];
    private TextView btnPalette, btnAuto, btnMotion, btnAudio, btnScenes, btnControls, btnReset, btnHide;
    private TextView btnAudioSynth, btnAudioMic, btnAudioFile;

    private TextView tvHudLine1, tvHudLine2, tvAudioLine, tvPaletteLabel;
    private final EnergyBar[] energyBars = new EnergyBar[4];
    private BeatDot beatDot;
    private int lastPaletteShown = -1;

    private ScrollView controlsScroll;
    private boolean controlsOpen = false;
    private SeekBar sbTime, sbMotion, sbBloom, sbThresh, sbExposure, sbFader, sbLens;
    private TextView tvTimeVal, tvMotionVal, tvBloomVal, tvThreshVal, tvExposureVal, tvFaderVal, tvLensVal;
    private TextView btnMirror, btnDepth, btnLut, btnAutoPal, btnLutLook, btnMirrorPreset;
    private boolean suppress = false;
    private boolean uiVisible = true;
    private boolean hudRunning = false;
    private long lastHudMs = 0;
    private final Runnable autoHideRunnable = new Runnable() {
        @Override public void run() { setUiVisible(false); }
    };
    private final Runnable hudRunnable = new Runnable() {
        @Override public void run() {
            if (!hudRunning) return;
            long now = System.currentTimeMillis();
            if (now - lastHudMs >= 90) {
                lastHudMs = now;
                updateHud();
            }
            handler.postDelayed(this, 33);
        }
    };

    public ControlOverlay(Context context, MainActivity activity) {
        super(context);
        this.activity = activity;
        dm = getResources().getDisplayMetrics().density;
        setClickable(false);
        setFocusable(false);
        uiLayer = new FrameLayout(context);
        ((FrameLayout) uiLayer).setClickable(false);
        addView(uiLayer, new FrameLayout.LayoutParams(-1, -1));
        buildTop();
        buildBottom();
        buildControls();
        refreshAll();
    }

    private int dp(float v) { return Math.round(v * dm); }
    private float sp(float v) { return TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, v, getResources().getDisplayMetrics()); }

    private GradientDrawable shape(float radiusDp, int fill, float strokeDp, int strokeColor) {
        GradientDrawable g = new GradientDrawable();
        g.setShape(GradientDrawable.RECTANGLE);
        g.setCornerRadius(dp(radiusDp));
        g.setColor(fill);
        if (strokeDp > 0) g.setStroke(Math.max(1, dp(strokeDp)), strokeColor);
        return g;
    }

    private GradientDrawable cardBg() {
        return shape(10f, 0xE0121630, 1f, 0x993A4688);
    }

    private TextView text(String s, float sizeSp, int color, Typeface tf) {
        TextView t = new TextView(getContext());
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sizeSp);
        t.setTextColor(color);
        t.setTypeface(tf);
        t.setIncludeFontPadding(false);
        t.setSingleLine(true);
        return t;
    }

    private TextView button(String s, float sizeSp, boolean primary) {
        TextView b = text(s, sizeSp, primary ? COL_ACCENT_DARK : COL_TEXT, tfBold);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(8), dp(4), dp(8), dp(4));
        b.setMinWidth(dp(34));
        b.setClickable(true);
        b.setFocusable(true);
        b.setBackground(primary ? shape(7f, COL_ACCENT, 0, 0) : shape(7f, 0xCC1A2040, 1f, 0x80404D9E));
        b.setElevation(dp(1));
        return b;
    }

    private LinearLayout.LayoutParams lp(int w, int h) {
        return new LinearLayout.LayoutParams(w, h);
    }
    private LinearLayout.LayoutParams lpMargins(int w, int h, int l, int t, int r, int b) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(w, h);
        p.setMargins(dp(l), dp(t), dp(r), dp(b));
        return p;
    }

    private void buildTop() {
        FrameLayout layer = (FrameLayout) uiLayer;
        // ---------------- Brand / effect card (top-left)
        LinearLayout brand = new LinearLayout(getContext());
        brand.setOrientation(LinearLayout.VERTICAL);
        brand.setBackground(cardBg());
        brand.setPadding(dp(11), dp(8), dp(12), dp(9));
        brand.setClickable(false);

        LinearLayout topRow = new LinearLayout(getContext());
        topRow.setOrientation(LinearLayout.HORIZONTAL);
        topRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView logo = text("AMAZING", 10f, COL_ACCENT, tfMono);
        logo.setLetterSpacing(0.14f);
        TextView slash = text(" // ", 10f, COL_MUTED, tfMonoReg);
        TextView lab = text("VULKAN LAB", 10f, COL_GOLD, tfMono);
        lab.setLetterSpacing(0.14f);
        topRow.addView(logo); topRow.addView(slash); topRow.addView(lab);
        brand.addView(topRow);

        tvEffectName = text("LOTUS MANDALA", 20f, COL_TEXT, tfHead);
        tvEffectName.setLetterSpacing(0.03f);
        tvEffectName.setPadding(0, dp(3), 0, 1);
        brand.addView(tvEffectName);

        tvEffectGroup = text("CORE · MESH PARTICLES", 9f, COL_ACCENT, tfMono);
        tvEffectGroup.setLetterSpacing(0.06f);
        brand.addView(tvEffectGroup);

        tvEffectDesc = text("", 10.5f, COL_MUTED, tfBold);
        tvEffectDesc.setSingleLine(false);
        tvEffectDesc.setMaxLines(2);
        tvEffectDesc.setPadding(0, dp(4), 0, 0);
        tvEffectDesc.setLineSpacing(0f, 0.95f);
        brand.addView(tvEffectDesc, new LinearLayout.LayoutParams(dp(306), -2));

        FrameLayout.LayoutParams blp = new FrameLayout.LayoutParams(-2, -2, Gravity.START | Gravity.TOP);
        blp.setMargins(dp(8), dp(8), 0, 0);
        layer.addView(brand, blp);

        // ---------------- HUD card (top-right)
        LinearLayout hud = new LinearLayout(getContext());
        hud.setOrientation(LinearLayout.VERTICAL);
        hud.setBackground(cardBg());
        hud.setPadding(dp(10), dp(7), dp(10), dp(8));
        hud.setClickable(false);

        LinearLayout hudRow1 = new LinearLayout(getContext());
        hudRow1.setOrientation(LinearLayout.HORIZONTAL);
        hudRow1.setGravity(Gravity.CENTER_VERTICAL);
        beatDot = new BeatDot(getContext());
        hudRow1.addView(beatDot, lp(dp(17), dp(17)));
        tvHudLine1 = text("FPS 30.0  GYRO 0.00  ACC 9.8", 9.2f, COL_TEXT, tfMono);
        LinearLayout.LayoutParams h1lp = lp(0, -2); h1lp.weight = 1; h1lp.leftMargin = dp(6);
        hudRow1.addView(tvHudLine1, h1lp);
        hud.addView(hudRow1);

        tvHudLine2 = text("YAW +000°  PIT +00°  MOTION ON", 9f, COL_MUTED, tfMonoReg);
        tvHudLine2.setPadding(0, dp(4), 0, 0);
        hud.addView(tvHudLine2);

        tvAudioLine = text("AUDIO SYNTH · 120 BPM", 8.6f, COL_GOLD, tfMono);
        tvAudioLine.setPadding(0, dp(4), 0, 0);
        hud.addView(tvAudioLine);

        LinearLayout palRow = new LinearLayout(getContext());
        palRow.setOrientation(LinearLayout.HORIZONTAL);
        palRow.setGravity(Gravity.CENTER_VERTICAL);
        palRow.setPadding(0, dp(3), 0, dp(4));
        TextView palCaption = text("COLOR STORY  ", 8.5f, COL_MUTED, tfMonoReg);
        tvPaletteLabel = text("SOLAR LOTUS", 9.2f, COL_GOLD, tfMono);
        tvPaletteLabel.setLetterSpacing(0.05f);
        palRow.addView(palCaption); palRow.addView(tvPaletteLabel);
        hud.addView(palRow);

        LinearLayout barsRow = new LinearLayout(getContext());
        barsRow.setOrientation(LinearLayout.HORIZONTAL);
        String[] bNames = {"HEAT", "MASS", "FLOW", "LIGHT"};
        int[] bColors = {0xFFFF7A45, COL_GOLD, COL_ACCENT, COL_PINK};
        for (int i = 0; i < 4; i++) {
            LinearLayout col = new LinearLayout(getContext());
            col.setOrientation(LinearLayout.VERTICAL);
            TextView labT = text(bNames[i] + " 0.00", 8f, COL_MUTED, tfMonoReg);
            ProgressBar bar = new ProgressBar(getContext(), null, android.R.attr.progressBarStyleHorizontal);
            bar.setMax(1000);
            bar.setProgressTintList(ColorStateList.valueOf(bColors[i]));
            bar.setProgressBackgroundTintList(ColorStateList.valueOf(0xFF29305C));
            bar.setMinimumHeight(dp(3));
            LinearLayout.LayoutParams bl = lp(-1, dp(4));
            bl.topMargin = dp(2);
            col.addView(labT);
            col.addView(bar, bl);
            LinearLayout.LayoutParams cl = lp(0, -2); cl.weight = 1;
            if (i > 0) cl.leftMargin = dp(8);
            barsRow.addView(col, cl);
            energyBars[i] = new EnergyBar(labT, bar, bNames[i]);
        }
        hud.addView(barsRow);

        FrameLayout.LayoutParams hlp = new FrameLayout.LayoutParams(dp(262), -2, Gravity.END | Gravity.TOP);
        hlp.setMargins(0, dp(8), dp(8), 0);
        layer.addView(hud, hlp);
    }

    private void buildBottom() {
        FrameLayout layer = (FrameLayout) uiLayer;
        bottomLayer = new LinearLayout(getContext());
        bottomLayer.setOrientation(LinearLayout.VERTICAL);
        bottomLayer.setClickable(false);
        bottomLayer.setPadding(dp(8), 0, dp(8), dp(7));

        // ---- Row 1: effect carousel
        LinearLayout strip = new LinearLayout(getContext());
        strip.setOrientation(LinearLayout.HORIZONTAL);
        strip.setGravity(Gravity.CENTER_VERTICAL);
        strip.setBackground(shape(10f, 0xD810142C, 1f, 0x80303C7C));
        strip.setPadding(dp(4), dp(3), dp(4), dp(3));

        TextView prev = button("◀", 10f, false);
        prev.setPadding(dp(7), dp(2), dp(7), dp(2));
        prev.setOnClickListener(v -> activity.selectEffect((activity.currentEffect() + EFFECT_NAMES.length - 1) % EFFECT_NAMES.length));
        prev.setContentDescription("Previous effect");
        strip.addView(prev);

        chipScroll = new HorizontalScrollView(getContext());
        chipScroll.setHorizontalScrollBarEnabled(false);
        chipScroll.setOverScrollMode(View.OVER_SCROLL_NEVER);
        chipScroll.setClipToPadding(false);
        chipRow = new LinearLayout(getContext());
        chipRow.setOrientation(LinearLayout.HORIZONTAL);
        chipRow.setGravity(Gravity.CENTER_VERTICAL);
        for (int i = 0; i < EFFECT_NAMES.length; i++) {
            final int idx = i;
            String label = String.format(Locale.US, "%02d  %s", i + 1, EFFECT_NAMES[i]);
            TextView chip = text(label, 9.3f, COL_TEXT, tfMono);
            chip.setGravity(Gravity.CENTER);
            chip.setPadding(dp(9), dp(4), dp(9), dp(4));
            chip.setClickable(true);
            chip.setFocusable(true);
            chip.setBackground(shape(14f, 0xCC1B2142, 1f, 0x66424E9C));
            LinearLayout.LayoutParams clp = lp(-2, -2);
            clp.rightMargin = dp(5);
            chipRow.addView(chip, clp);
            chip.setOnClickListener(v -> activity.selectEffect(idx));
            chipViews[i] = chip;
        }
        chipScroll.addView(chipRow, new HorizontalScrollView.LayoutParams(-2, -2));
        LinearLayout.LayoutParams sclp = lp(0, -2); sclp.weight = 1; sclp.leftMargin = dp(4); sclp.rightMargin = dp(4);
        strip.addView(chipScroll, sclp);

        TextView next = button("▶", 10f, false);
        next.setPadding(dp(7), dp(2), dp(7), dp(2));
        next.setOnClickListener(v -> activity.selectEffect((activity.currentEffect() + 1) % EFFECT_NAMES.length));
        next.setContentDescription("Next effect");
        strip.addView(next);
        bottomLayer.addView(strip, new LinearLayout.LayoutParams(-1, -2));

        // ---- Row 2: output modes, palette, auto tour, motion, controls, reset, hide
        LinearLayout tools = new LinearLayout(getContext());
        tools.setOrientation(LinearLayout.HORIZONTAL);
        tools.setGravity(Gravity.CENTER_VERTICAL);
        tools.setPadding(0, dp(5), 0, 0);

        for (int i = 0; i < 4; i++) {
            final int mode = i;
            final int[] styles = {0};
            TextView b = button(MODE_NAMES[i], 9f, false);
            b.setOnClickListener(v -> activity.selectOutputMode(mode));
            b.setContentDescription("Output mode " + MODE_NAMES[i]);
            LinearLayout.LayoutParams mlp = lp(-2, dp(26));
            if (i > 0) mlp.leftMargin = dp(4);
            tools.addView(b, mlp);
            modeButtons[i] = b;
        }
        // small separator
        View sep = new View(getContext());
        sep.setBackgroundColor(0x663A4688);
        LinearLayout.LayoutParams seplp = lp(dp(1), dp(18)); seplp.leftMargin = dp(8); seplp.rightMargin = dp(8);
        tools.addView(sep, seplp);

        btnPalette = button("PALETTE", 9f, false);
        btnPalette.setOnClickListener(v -> activity.nextPalette());
        btnPalette.setContentDescription("Next Color Story palette");
        tools.addView(btnPalette, lp(-2, dp(26)));

        btnAuto = button("AUTO TOUR", 9f, false);
        btnAuto.setOnClickListener(v -> activity.toggleAutoTour());
        tools.addView(btnAuto, lpMargins(-2, dp(26), 4, 0, 0, 0));

        btnMotion = button("MOTION", 9f, false);
        btnMotion.setOnClickListener(v -> activity.toggleSensors());
        btnMotion.setContentDescription("Toggle motion sensors");
        tools.addView(btnMotion, lpMargins(-2, dp(26), 4, 0, 0, 0));

        btnAudio = button("AUDIO: SYNTH", 9f, false);
        btnAudio.setOnClickListener(v -> activity.cycleAudioSource());
        btnAudio.setContentDescription("Cycle audio input: synthetic clock, microphone, picked music file");
        tools.addView(btnAudio, lpMargins(-2, dp(26), 4, 0, 0, 0));

        btnScenes = button("SCENES", 9f, false);
        btnScenes.setOnClickListener(v -> activity.openSceneMenu());
        btnScenes.setContentDescription("Open interactive scene menu with thumbnails and settings");
        tools.addView(btnScenes, lpMargins(-2, dp(26), 4, 0, 0, 0));

        btnControls = button("CONTROLS", 9f, false);
        btnControls.setOnClickListener(v -> setControlsOpen(!controlsOpen));
        tools.addView(btnControls, lpMargins(-2, dp(26), 4, 0, 0, 0));

        btnReset = button("RESET", 9f, false);
        btnReset.setOnClickListener(v -> activity.resetView());
        btnReset.setContentDescription("Reset view and energy");
        tools.addView(btnReset, lpMargins(-2, dp(26), 4, 0, 0, 0));

        btnHide = button("HIDE", 9f, false);
        btnHide.setOnClickListener(v -> setUiVisible(false));
        btnHide.setContentDescription("Hide interface");
        tools.addView(btnHide, lpMargins(-2, dp(26), 4, 0, 0, 0));

        bottomLayer.addView(tools, new LinearLayout.LayoutParams(-1, -2));

        FrameLayout.LayoutParams blp = new FrameLayout.LayoutParams(-1, -2, Gravity.START | Gravity.BOTTOM);
        layer.addView(bottomLayer, blp);
    }

    private TextView sliderLabel(String name) {
        TextView t = text(name, 8.6f, COL_MUTED, tfMono);
        t.setLetterSpacing(0.05f);
        return t;
    }

    private LinearLayout sliderRow(String name, int max, int progress, final int paramIndex, final float min, final float maxVal,
                                   final boolean fraction, final String suffix, final SeekBar[] sbOut, final TextView[] tvOut) {
        LinearLayout row = new LinearLayout(getContext());
        row.setOrientation(LinearLayout.VERTICAL);
        row.setPadding(0, dp(1), 0, dp(2));
        LinearLayout head = new LinearLayout(getContext());
        head.setOrientation(LinearLayout.HORIZONTAL);
        TextView nameT = sliderLabel(name);
        TextView valT = text("", 8.8f, COL_ACCENT, tfMono);
        LinearLayout.LayoutParams l1 = lp(0, -2); l1.weight = 1;
        head.addView(nameT, l1);
        head.addView(valT);
        row.addView(head);
        SeekBar sb = new SeekBar(getContext());
        sb.setMax(max);
        sb.setProgress(progress);
        sb.setPadding(0, 0, 0, 0);
        sb.setMinimumHeight(dp(22));
        sb.setProgressTintList(ColorStateList.valueOf(COL_ACCENT));
        sb.setThumbTintList(ColorStateList.valueOf(COL_ACCENT));
        sb.setProgressBackgroundTintList(ColorStateList.valueOf(0xFF2B3262));
        LinearLayout.LayoutParams slp = lp(-1, dp(26));
        row.addView(sb, slp);
        sbOut[0] = sb;
        tvOut[0] = valT;
        final float[] ref = new float[1];
        ref[0] = progress / (float) max;
        updateSliderText(valT, paramIndex, min, maxVal, suffix, fraction);
        sb.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar seekBar, int p, boolean fromUser) {
                if (!fromUser && !suppress) { /* programmatic refresh */ }
                if (suppress) return;
                float f = p / (float) max;
                float value = min + (maxVal - min) * f;
                if (paramIndex == 0) value = Math.max(0.01f, value);
                activity.params[paramIndex] = value;
                activity.applyParams();
                updateSliderText(valT, paramIndex, min, maxVal, suffix, fraction);
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) { activity.cancelOverlayAutoHide(); }
            @Override public void onStopTrackingTouch(SeekBar seekBar) { }
        });
        return row;
    }

    private void updateSliderText(TextView tv, int paramIndex, float min, float maxVal, String suffix, boolean fraction) {
        float value = activity.params[paramIndex];
        if (fraction) tv.setText(String.format(Locale.US, "%.2f%s", value, suffix));
        else if (paramIndex == 4) tv.setText(String.format(Locale.US, "%+.2f EV", value));
        else if (paramIndex == 8) tv.setText(String.format(Locale.US, "%d%%", Math.round(value * 100f)));
        else if (paramIndex == 11) tv.setText(String.format(Locale.US, "%.2f", value));
        else tv.setText(String.format(Locale.US, "%.2f%s", value, suffix));
    }

    private void buildControls() {
        controlsScroll = new ScrollView(getContext());
        controlsScroll.setBackground(cardBg());
        controlsScroll.setPadding(dp(10), dp(8), dp(10), dp(8));
        controlsScroll.setFillViewport(false);
        controlsScroll.setClickable(true);
        controlsScroll.setVisibility(View.GONE);
        LinearLayout box = new LinearLayout(getContext());
        box.setOrientation(LinearLayout.VERTICAL);

        LinearLayout titleRow = new LinearLayout(getContext());
        titleRow.setOrientation(LinearLayout.HORIZONTAL);
        titleRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView title = text("LIVE CONTROLS", 11f, COL_ACCENT, tfHead);
        title.setLetterSpacing(0.08f);
        LinearLayout.LayoutParams tl = lp(0, -2); tl.weight = 1;
        titleRow.addView(title, tl);
        TextView close = button("×", 11f, false);
        close.setPadding(dp(8), dp(1), dp(8), dp(2));
        close.setOnClickListener(v -> setControlsOpen(false));
        titleRow.addView(close);
        box.addView(titleRow);

        // Audio input row: synthetic clock / microphone FFT / picked music file.
        LinearLayout audioRow = new LinearLayout(getContext());
        audioRow.setOrientation(LinearLayout.HORIZONTAL);
        audioRow.setGravity(Gravity.CENTER_VERTICAL);
        audioRow.setPadding(0, dp(5), 0, dp(2));
        TextView audioLabel = text("AUDIO", 8.6f, COL_MUTED, tfMono);
        LinearLayout.LayoutParams al = lp(0, -2); al.weight = 1;
        audioRow.addView(audioLabel, al);
        btnAudioSynth = button("SYNTH", 8.4f, false);
        btnAudioMic = button("MIC", 8.4f, false);
        btnAudioFile = button("FILE", 8.4f, false);
        btnAudioSynth.setOnClickListener(v -> activity.setAudioMode(AudioAnalyzer.MODE_OFF));
        btnAudioMic.setOnClickListener(v -> activity.setAudioMode(AudioAnalyzer.MODE_MIC));
        btnAudioFile.setOnClickListener(v -> activity.setAudioMode(AudioAnalyzer.MODE_FILE));
        LinearLayout.LayoutParams ab = lp(-2, dp(24));
        if (btnAudioSynth != null) { ab.rightMargin = dp(4); audioRow.addView(btnAudioSynth, ab); }
        LinearLayout.LayoutParams ab2 = lp(-2, dp(24)); ab2.rightMargin = dp(4); audioRow.addView(btnAudioMic, ab2);
        audioRow.addView(btnAudioFile, lp(-2, dp(24)));
        box.addView(audioRow);

        final SeekBar[] s1 = new SeekBar[1], s2 = new SeekBar[1], s3 = new SeekBar[1], s4 = new SeekBar[1],
                s5 = new SeekBar[1], s6 = new SeekBar[1], s7 = new SeekBar[1];
        final TextView[] t1 = new TextView[1], t2 = new TextView[1], t3 = new TextView[1], t4 = new TextView[1],
                t5 = new TextView[1], t6 = new TextView[1], t7 = new TextView[1];
        box.addView(sliderRow("TIME DILATION", 1000, Math.round(progressFor(0, 0.01f, 2.0f) * 1000f), 0, 0.01f, 2.0f, true, "×", s1, t1));
        box.addView(sliderRow("MOTION REACTIVITY", 1000, Math.round(progressFor(1, 0.0f, 2.0f) * 1000f), 1, 0.0f, 2.0f, true, "", s2, t2));
        box.addView(sliderRow("BLOOM INTENSITY", 1000, Math.round(progressFor(2, 0.0f, 2.0f) * 1000f), 2, 0.0f, 2.0f, true, "", s3, t3));
        box.addView(sliderRow("BLOOM THRESHOLD", 1000, Math.round(progressFor(3, 0.2f, 1.6f) * 1000f), 3, 0.2f, 1.6f, true, "", s4, t4));
        box.addView(sliderRow("EXPOSURE", 1000, Math.round(progressFor(4, -1.5f, 1.5f) * 1000f), 4, -1.5f, 1.5f, false, " EV", s5, t5));
        box.addView(sliderRow("FADER", 1000, Math.round(activity.params[8] * 1000f), 8, 0.0f, 1.0f, false, "", s6, t6));
        box.addView(sliderRow("VR LENS DISTORTION", 1000, Math.round(progressFor(11, 0.0f, 0.4f) * 1000f), 11, 0.0f, 0.4f, false, "", s7, t7));
        sbTime = s1[0]; sbMotion = s2[0]; sbBloom = s3[0]; sbThresh = s4[0]; sbExposure = s5[0]; sbFader = s6[0]; sbLens = s7[0];
        tvTimeVal = t1[0]; tvMotionVal = t2[0]; tvBloomVal = t3[0]; tvThreshVal = t4[0]; tvExposureVal = t5[0]; tvFaderVal = t6[0]; tvLensVal = t7[0];

        // Post-process toggle row 1
        LinearLayout toggles1 = new LinearLayout(getContext());
        toggles1.setOrientation(LinearLayout.HORIZONTAL);
        toggles1.setPadding(0, dp(5), 0, 0);
        btnMirror = button("MIRROR", 8.7f, false);
        btnDepth = button("DEPTH", 8.7f, false);
        btnLut = button("LUT", 8.7f, false);
        btnAutoPal = button("AUTO PAL", 8.7f, false);
        btnMirror.setOnClickListener(v -> { activity.params[5] = activity.params[5] > 0.5f ? 0f : 1f; activity.applyParams(); refreshControls(); });
        btnDepth.setOnClickListener(v -> { activity.params[6] = activity.params[6] > 0.5f ? 0f : 1f; activity.applyParams(); refreshControls(); });
        btnLut.setOnClickListener(v -> { activity.params[7] = activity.params[7] > 0.5f ? 0f : 1f; activity.applyParams(); refreshControls(); });
        btnAutoPal.setOnClickListener(v -> { activity.params[9] = activity.params[9] > 0.5f ? 0f : 1f; activity.applyParams(); refreshControls(); });
        LinearLayout.LayoutParams tg = lp(0, dp(25)); tg.weight = 1; tg.rightMargin = dp(4);
        toggles1.addView(btnMirror, tg);
        LinearLayout.LayoutParams tg2 = lp(0, dp(25)); tg2.weight = 1; tg2.rightMargin = dp(4);
        toggles1.addView(btnDepth, tg2);
        LinearLayout.LayoutParams tg3 = lp(0, dp(25)); tg3.weight = 1; tg3.rightMargin = dp(4);
        toggles1.addView(btnLut, tg3);
        toggles1.addView(btnAutoPal, withWeight(lp(0, dp(25)), 1f));
        box.addView(toggles1);

        // Row 2: LUT look + mirror preset + fader colour
        LinearLayout toggles2 = new LinearLayout(getContext());
        toggles2.setOrientation(LinearLayout.HORIZONTAL);
        toggles2.setPadding(0, dp(4), 0, 0);
        btnLutLook = button("LUT: JEWEL", 8.7f, false);
        btnLutLook.setOnClickListener(v -> {
            int cur = Math.round(activity.params[12]);
            activity.params[12] = (cur + 1) % 3;
            activity.params[7] = 1f;
            activity.applyParams(); refreshControls();
        });
        btnMirrorPreset = button("MIRROR: 2×2", 8.7f, false);
        btnMirrorPreset.setOnClickListener(v -> {
            int mx = Math.round(activity.params[13]), my = Math.round(activity.params[14]);
            int idx = 0;
            for (int i = 0; i < MIRROR_PRESETS.length; i++) if (MIRROR_PRESETS[i][0] == mx && MIRROR_PRESETS[i][1] == my) idx = i;
            int nxt = (idx + 1) % MIRROR_PRESETS.length;
            activity.params[13] = MIRROR_PRESETS[nxt][0]; activity.params[14] = MIRROR_PRESETS[nxt][1];
            activity.params[5] = 1f;
            activity.applyParams(); refreshControls();
        });
        TextView btnFaderCol = button("FADE: BLACK", 8.7f, false);
        btnFaderCol.setOnClickListener(v -> {
            activity.params[15] = activity.params[15] > 0.5f ? 0f : 1f;
            activity.applyParams(); refreshControls();
            btnFaderCol.setText(activity.params[15] > 0.5f ? "FADE: WHITE" : "FADE: BLACK");
        });
        btnFaderCol.setTag("btnFaderCol");
        LinearLayout.LayoutParams t21 = lp(0, dp(25)); t21.weight = 1; t21.rightMargin = dp(4);
        toggles2.addView(btnLutLook, t21);
        LinearLayout.LayoutParams t22 = lp(0, dp(25)); t22.weight = 1; t22.rightMargin = dp(4);
        toggles2.addView(btnMirrorPreset, t22);
        toggles2.addView(btnFaderCol, withWeight(lp(0, dp(25)), 1f));
        box.addView(toggles2);

        TextView hint = text("Touch canvas: drag = look + lens/style · hold = nozzle burst", 8.2f, COL_MUTED, tfMonoReg);
        hint.setSingleLine(false);
        hint.setPadding(0, dp(6), 0, 0);
        box.addView(hint);

        controlsScroll.addView(box, new ScrollView.LayoutParams(-1, -2));
        FrameLayout.LayoutParams clp = new FrameLayout.LayoutParams(dp(278), -2, Gravity.END | Gravity.TOP);
        clp.setMargins(0, dp(78), dp(8), 0);
        // constrain the panel height to the space above the bottom bar
        FrameLayout layer = (FrameLayout) uiLayer;
        layer.addView(controlsScroll, clp);
        controlsScroll.post(() -> {
            ViewGroup.LayoutParams p = controlsScroll.getLayoutParams();
            int avail = Math.max(dp(140), layer.getHeight() - dp(78) - dp(62));
            p.height = avail;
            controlsScroll.setLayoutParams(p);
        });
    }

    private LinearLayout.LayoutParams withWeight(LinearLayout.LayoutParams p, float w) {
        p.weight = w; return p;
    }

    private float progressFor(int paramIndex, float min, float maxVal) {
        float v = activity.params[paramIndex];
        return Math.max(0f, Math.min(1f, (v - min) / (maxVal - min)));
    }

    private void styleToggle(TextView b, boolean active) {
        b.setBackground(active ? shape(7f, COL_ACCENT, 0, 0) : shape(7f, 0xCC1A2040, 1f, 0x80404D9E));
        b.setTextColor(active ? COL_ACCENT_DARK : COL_TEXT);
    }

    public void refreshAll() {
        refreshEffectInfo();
        refreshToolButtons();
        refreshControls();
    }

    public void refreshEffectInfo() {
        int e = activity.currentEffect();
        tvEffectName.setText(EFFECT_NAMES[e]);
        tvEffectGroup.setText(EFFECT_GROUPS[e]);
        tvEffectDesc.setText(EFFECT_DESCRIPTIONS[e]);
        for (int i = 0; i < chipViews.length; i++) {
            TextView c = chipViews[i];
            boolean sel = (i == e);
            c.setBackground(shape(14f, sel ? COL_ACCENT : 0xCC1B2142, 1f, sel ? 0xFFB8FFF8 : 0x66424E9C));
            c.setTextColor(sel ? COL_ACCENT_DARK : COL_TEXT);
            c.setTypeface(sel ? tfMono : tfMonoReg);
        }
        final TextView selected = chipViews[e];
        if (chipScroll != null && selected != null) {
            chipScroll.post(() -> {
                int target = Math.max(0, selected.getLeft() - dp(70));
                chipScroll.smoothScrollTo(target, 0);
            });
        }
    }

    public void refreshToolButtons() {
        int mode = activity.outputMode();
        for (int i = 0; i < 4; i++) {
            styleToggle(modeButtons[i], i == mode);
            modeButtons[i].setBackground(i == mode ? shape(7f, COL_ACCENT, 0, 0) : shape(7f, 0xCC1A2040, 1f, 0x80404D9E));
        }
        styleToggle(btnAuto, activity.isAutoTour());
        styleToggle(btnControls, controlsOpen);
        boolean motion = activity.params[10] > 0.5f;
        styleToggle(btnMotion, motion);
        btnMotion.setText(motion ? "MOTION ON" : "MOTION OFF");
        boolean audioOn = activity.audioMode() != AudioAnalyzer.MODE_OFF;
        btnAudio.setText(activity.audioButtonLabel());
        styleToggle(btnAudio, audioOn);
        styleToggle(btnScenes, false);
        styleToggle(btnPalette, false);
        styleToggle(btnReset, false);
        styleToggle(btnHide, false);
        btnPalette.setBackground(shape(7f, 0xCC1A2040, 1f, 0x80404D9E));
        btnScenes.setBackground(shape(7f, 0xCC1A2040, 1f, 0x80404D9E));
    }

    public void refreshControls() {
        if (btnMirror == null) return;
        suppress = true;
        if (sbTime != null) {
            sbTime.setProgress(Math.round(progressFor(0, 0.01f, 2.0f) * 1000f));
            sbMotion.setProgress(Math.round(progressFor(1, 0.0f, 2.0f) * 1000f));
            sbBloom.setProgress(Math.round(progressFor(2, 0.0f, 2.0f) * 1000f));
            sbThresh.setProgress(Math.round(progressFor(3, 0.2f, 1.6f) * 1000f));
            sbExposure.setProgress(Math.round(progressFor(4, -1.5f, 1.5f) * 1000f));
            sbFader.setProgress(Math.round(activity.params[8] * 1000f));
            sbLens.setProgress(Math.round(progressFor(11, 0.0f, 0.4f) * 1000f));
            updateSliderText(tvTimeVal, 0, 0.01f, 2.0f, "×", true);
            updateSliderText(tvMotionVal, 1, 0.0f, 2.0f, "", true);
            updateSliderText(tvBloomVal, 2, 0.0f, 2.0f, "", true);
            updateSliderText(tvThreshVal, 3, 0.2f, 1.6f, "", true);
            updateSliderText(tvExposureVal, 4, -1.5f, 1.5f, "", false);
            updateSliderText(tvFaderVal, 8, 0.0f, 1.0f, "", false);
            updateSliderText(tvLensVal, 11, 0.0f, 0.4f, "", false);
        }
        styleToggle(btnMirror, activity.params[5] > 0.5f);
        styleToggle(btnDepth, activity.params[6] > 0.5f);
        styleToggle(btnLut, activity.params[7] > 0.5f);
        styleToggle(btnAutoPal, activity.params[9] > 0.5f);
        int lut = Math.round(activity.params[12]);
        btnLutLook.setText("LUT: " + LUT_NAMES[Math.max(0, Math.min(2, lut))]);
        btnMirrorPreset.setText(String.format(Locale.US, "MIRROR: %d×%d", Math.round(activity.params[13]), Math.round(activity.params[14])));
        TextView btnFaderCol = findViewWithTag("btnFaderCol");
        if (btnFaderCol != null) btnFaderCol.setText(activity.params[15] > 0.5f ? "FADE: WHITE" : "FADE: BLACK");
        int audioMode = activity.audioMode();
        if (btnAudioSynth != null) {
            styleToggle(btnAudioSynth, audioMode == AudioAnalyzer.MODE_OFF);
            styleToggle(btnAudioMic, audioMode == AudioAnalyzer.MODE_MIC);
            styleToggle(btnAudioFile, audioMode == AudioAnalyzer.MODE_FILE);
        }
        suppress = false;
    }

    private void setControlsOpen(boolean open) {
        controlsOpen = open;
        controlsScroll.setVisibility(open ? View.VISIBLE : View.GONE);
        refreshToolButtons();
    }

    public void scheduleAutoHide(long delayMs) {
        cancelOverlayAutoHide();
        handler.postDelayed(autoHideRunnable, delayMs);
    }

    public void cancelOverlayAutoHide() {
        handler.removeCallbacks(autoHideRunnable);
    }

    public void setUiVisible(boolean visible) {
        uiVisible = visible;
        uiLayer.setVisibility(visible ? View.VISIBLE : View.GONE);
        if (!visible) setControlsOpen(false);
    }

    public boolean isUiVisible() {
        return uiVisible;
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent ev) {
        boolean handled = super.dispatchTouchEvent(ev);
        if (handled && activity.outputMode() == 1 && uiVisible) {
            // Keep the controls alive while the user is touching them in VR mode.
            cancelOverlayAutoHide();
            int action = ev.getActionMasked();
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                scheduleAutoHide(6500);
            }
        }
        return handled;
    }

    public void showUi() {
        if (!uiVisible) setUiVisible(true);
        if (activity.outputMode() == 1) scheduleAutoHide(7000);
    }

    // ---------------- HUD updates
    public void startHud() {
        if (hudRunning) return;
        hudRunning = true;
        handler.post(hudRunnable);
    }

    public void stopHud() {
        hudRunning = false;
        handler.removeCallbacks(hudRunnable);
    }

    public void onDestroy() {
        stopHud();
        cancelOverlayAutoHide();
    }

    private void updateHud() {
        if (!uiVisible) return;
        activity.pullStats(stats);
        float fps = stats[0], gyro = stats[10], acc = stats[11];
        float yaw = stats[8], pitch = stats[9];
        tvHudLine1.setText(String.format(Locale.US, "FPS %4.1f  GYRO %.2f  ACC %.1f", fps, gyro, acc));
        boolean motion = activity.params[10] > 0.5f;
        tvHudLine2.setText(String.format(Locale.US, "YAW %+04.0f°  PIT %+03.0f°  %s", yaw, pitch, motion ? "MOTION ON" : "MOTION OFF"));
        if (tvAudioLine != null) {
            boolean audioLive = stats[21] > 0.5f;
            if (audioLive) {
                tvAudioLine.setText(String.format(Locale.US, "AUDIO %s  LVL %.2f  B %.2f  M %.2f  H %.2f",
                        activity.audioModeLabel(), stats[16], stats[17], stats[18], stats[19]));
            } else {
                String detail = activity.audioDetail();
                boolean off = activity.audioMode() == AudioAnalyzer.MODE_OFF;
                tvAudioLine.setText(off ? "AUDIO SYNTH · 120 BPM"
                        : ("AUDIO " + activity.audioModeLabel() + " · " + detail).toUpperCase(Locale.US));
            }
            int maxLen = 40;
            if (tvAudioLine.getText().length() > maxLen) {
                tvAudioLine.setText(tvAudioLine.getText().subSequence(0, maxLen - 1) + "…");
            }
        }
        int pal = Math.max(0, Math.min(PALETTE_NAMES.length - 1, Math.round(stats[12])));
        if (pal != lastPaletteShown) {
            lastPaletteShown = pal;
            activity.selectedPaletteShown = pal;
        }
        boolean auto = activity.params[9] > 0.5f;
        tvPaletteLabel.setText(PALETTE_NAMES[pal] + (auto ? "  ↻" : ""));
        for (int i = 0; i < 4; i++) energyBars[i].set(stats[2 + i]);
        beatDot.setPulse(stats[7]);
    }

    private final class EnergyBar {
        final TextView label;
        final ProgressBar bar;
        final String name;
        EnergyBar(TextView label, ProgressBar bar, String name) { this.label = label; this.bar = bar; this.name = name; }
        void set(float v) {
            v = Math.max(0f, Math.min(1f, v));
            bar.setProgress(Math.round(v * 1000f));
            label.setText(String.format(Locale.US, "%s %.2f", name, v));
        }
    }

    /** Pulsing beat indicator drawn with Canvas. */
    private final class BeatDot extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private float pulse = 0.5f;
        BeatDot(Context c) { super(c); }
        void setPulse(float p) { pulse = Math.max(0f, Math.min(1f, p)); invalidate(); }
        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            float w = getWidth(), h = getHeight();
            float cx = w * 0.5f, cy = h * 0.5f;
            float r = Math.min(w, h) * 0.5f;
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(Math.max(1.5f, r * 0.16f));
            paint.setColor(Color.argb((int) (70 + 150 * pulse), 66, 245, 230));
            canvas.drawCircle(cx, cy, r * (0.84f - 0.22f * pulse), paint);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(pulse > 0.62f ? COL_GOLD : COL_ACCENT);
            canvas.drawCircle(cx, cy, r * (0.30f + 0.28f * pulse), paint);
        }
    }
}
