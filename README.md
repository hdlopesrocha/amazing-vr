# Amazing

A **native Android Vulkan app** built around the rendering-architecture, visual-effects, modulation, material, post-process and output-mode ideas documented in the reference technical report. It turns those ideas and ten proposed **Creative Frontiers** effects into a single real-time, sensor-reactive instrument called **Amazing**.

- **Renderer:** hand-written C++20 + raw Vulkan 1.1 (`app/src/main/cpp`), no engine, no game framework, no GPU compute extension required.
- **Platform layer:** Java (`MainActivity`, `ControlOverlay`, `SensorController`, `VulkanView`, `NativeBridge`).
- **Shaders:** hand-written GLSL 450 in `shaders/`, compiled to SPIR-V (`glslc`) into `app/src/main/assets/shaders`.
- **Showcase & download site:** Vue 3 + Vite app in `web/` — describes every effect, the sensor model, outputs and architecture, and serves the signed APK/AAB, checksums and release notes.
- **Tested devices:** Android 15 (API 35) x86_64 emulator, Vulkan 1.3 via SwiftShader (1600×720 screenshots; signed release smoke-tested at 2400×1080). On hardware Vulkan GPUs it runs the same pipelines at higher internal resolution.

> **Screenshots:** `docs/screenshots/` contains emulator captures of the UI, controls drawer, all frontier effects, stereo VR, 360° equirectangular and fulldome outputs.

---

## 1. Run it

### Published release (v1.4.2 — signed, GitHub Releases + GitHub Pages)

- **Web showcase (GitHub Pages):** <https://hdlopesrocha.github.io/amazing-vr/>
- **GitHub Release:** <https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.4.2>
- **Source repository:** <https://github.com/hdlopesrocha/amazing-vr> (`master`, tag `v1.4.2`) · published site branch: `gh-pages`
- **Always-latest APK:** <https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk>
- **Versioned APK:** <https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/amazing-v1.4.2.apk>

Release assets (staged in `releases/`, attached to the GitHub Release, and linked from the web app):

| Asset | Purpose |
|---|---|
| `amazing-v1.4.2.apk` | Signed, zipaligned APK pinned to this release (1.51 MB) |
| `amazing-latest.apk` | Byte-identical “latest” alias; `/releases/latest/download/amazing-latest.apk` always resolves to the newest release |
| `amazing-v1.4.2.aab` | Signed Android App Bundle for Play Console upload (1.29 MB) |
| `SHA256SUMS` / `RELEASE_NOTES.md` | Checksums and release notes |

```bash
# install the published APK
curl -L -o amazing-v1.4.2.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/amazing-v1.4.2.apk
adb install -r amazing-v1.4.2.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Release details:

- `versionName 1.4.2`, `versionCode 10`, `minSdk 28`, `targetSdk 35`, ABIs `arm64-v8a` + `x86_64`, `debuggable=false`.
- Signed with APK Signature Scheme v2 (RSA 4096), zipalign 4-byte verified.
- APK signer cert SHA-256: `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`.
- APK SHA-256: `2e078db41588c9ad62c373879aaf517c71412c217913c0755f3b4d4356c4a0a2` (both `amazing-v1.4.2.apk` and `amazing-latest.apk`).
- Signing key: `keystore/amazing-release.jks` (alias `amazing`); credentials: `keystore.properties`. Both are excluded from version control via `.gitignore` — **back them up** and keep them private; use the same key for every future update. The signed release binaries in `releases/` are committed so the CI release workflow never needs the signing key.

Reproduce or refresh the release package after changes:

```bash
./scripts/build_shaders.sh     # only if shaders/ changed
./scripts/publish_release.sh   # build + verify + stage amazing-v1.4.2.apk, amazing-latest.apk, amazing-v1.4.2.aab, SHA256SUMS
git add releases && git commit -m "release: v1.4.2" && git tag v1.4.2
git push origin master --tags
```

- Pushing tag `v*` triggers **`.github/workflows/release.yml` (Release APK)**, which verifies the staged assets and creates/updates the GitHub Release with `amazing-v1.4.2.apk`, `amazing-latest.apk`, `amazing-v1.4.2.aab` and `SHA256SUMS`.
- Pushing `master` triggers **`.github/workflows/pages.yml` (Deploy Vue showcase)**, which builds the Vue app and force-pushes the static bundle to `gh-pages`. GitHub Pages (Settings → Pages → Deploy from a branch → `gh-pages` / root) publishes it at <https://hdlopesrocha.github.io/amazing-vr/>.

### Debug build

```
app/build/outputs/apk/debug/app-debug.apk
```

```bash
adb -s emulator-5554 install -r app/build/outputs/apk/debug/app-debug.apk
adb -s emulator-5554 shell am start -n com.amazingvr.app/.MainActivity
```

The app is landscape (`sensorLandscape`), full-screen, immersive and keeps the screen on.

### Rebuild from source

```bash
cd /home/hdlrocha/amazing-vr
./scripts/build_shaders.sh          # optional: only needed after editing shaders/*.glsl
./gradlew --offline assembleDebug   # or assembleRelease / bundleRelease (uses keystore.properties)
```

Environment notes:

- `local.properties` points at the Android SDK (`/home/hdlrocha/android-sdk`, platform 35, build-tools 35.0.0, NDK 27.2.12479018, CMake 3.22.1).
- `gradle.properties` pins `org.gradle.java.home` to `/home/hdlrocha/.jdks/jdk-21.0.13.1+2` because the system JRE in this environment has no `javac`. Change it to any JDK 21 installation on another machine.
- Gradle wrapper: 8.10.2, AGP 8.8.1. Everything builds offline with the existing cache.
- `glslc` (system package or NDK shader-tools) is only needed when recompiling GLSL. Compiled SPIR-V files live under `app/src/main/assets/shaders/` and are committed, so the Gradle build alone is sufficient.
- GLSL sources live in top-level `shaders/`, **not** `app/src/main/shaders/`. AGP automatically compiles `.frag`/`.vert` files found under `app/src/main/shaders` and merges them as `assets/shaders/*.spv`; keeping sources out of that folder prevents AGP from overwriting the per-effect stage variants and two post variants produced by `scripts/build_shaders.sh` (and removes the stale duplicate shaders that were bloating earlier builds).

### Emulator sensors

The app consumes Android's synthetic `TYPE_ROTATION_VECTOR` (or `TYPE_GAME_ROTATION_VECTOR`), `TYPE_GYROSCOPE`, `TYPE_ACCELEROMETER` and `TYPE_LINEAR_ACCELERATION`. On the emulator you can drive it without code changes, e.g.:

```bash
# Tilt / reorient (the screen remapped rotation matrix updates when gravity/magnetic field change)
adb -s emulator-5554 emu sensor set acceleration 0:8.5:4.9
adb -s emulator-5554 emu sensor set magnetic-field 0:32.4:-36.4
# Shake / spin for Heat, Flow, Light and Mass (reversal) energy
adb -s emulator-5554 emu sensor set gyroscope 2.2:0.4:0
adb -s emulator-5554 emu sensor set gyroscope -2.4:-0.5:0
adb -s emulator-5554 emu sensor set acceleration 0:14.5:7.5
# Restore
adb -s emulator-5554 emu sensor set gyroscope 0:0:0
adb -s emulator-5554 emu sensor set acceleration 0:9.77631:0.812349
adb -s emulator-5554 emu sensor set magnetic-field 0:9.88766:-47.7452
```

The first **real** rotation-vector sample is used as the startup reference: the camera aligns to the scene stage and then follows relative head rotation. No synthetic identity sample is injected, so the launch view is consistent regardless of how the phone is held. If the rotation-vector sensor is unavailable the camera falls back to a neutral forward view and remains controllable by drag.

### Web showcase & download site (Vue 3, GitHub Pages)

A companion **Vue 3 + Vite** landing site lives in `web/` and is published to GitHub Pages from the `gh-pages` branch.

- **Live site:** <https://hdlopesrocha.github.io/amazing-vr/> · **`gh-pages` branch:** <https://github.com/hdlopesrocha/amazing-vr/tree/gh-pages>
- **Local preview:** `http://localhost:4173/` (served from `web/dist/`).
- **Run it yourself:**
  ```bash
  cd web
  npm install       # Vue 3, Vite 8, lucide-vue-next, self-hosted fonts
  npm run dev       # syncs assets + Vite dev server at http://localhost:5173
  npm run build     # syncs assets + static production bundle in web/dist (~1.8 MB)
  npm run preview   # serves web/dist at http://localhost:4173
  ```
- **Download from the web app:** the **Download APK** buttons link to GitHub Releases:
  - Header/hero → `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
  - Download panel → versioned `amazing-v1.4.2.apk`, latest alias `amazing-latest.apk`, AAB `amazing-v1.4.2.aab`, `SHA256SUMS`, release notes.
  The APK/AAB are hosted on GitHub Releases rather than duplicated inside GitHub Pages. `web/scripts/sync-assets.mjs` verifies the staged artifacts against `SHA256SUMS`, keeps `amazing-latest.apk` byte-identical to the versioned APK, and generates `web/public/downloads/release.json` (version, sizes, hashes, signer cert, GitHub URLs) which the site fetches at runtime.
- **Content:** hero with auto-advancing 6-effect carousel and APK CTA; full 17-effect explorer with filter tabs and detail modal (report basis, mechanism bullets, systems); sensor-lab section with copyable ADB commands and an interactive simulated telemetry instrument (spin/reversal/shake/settle); four output modes + post chain; five-stage frame graph, implementation stats and scope caveats; download panel with pinned/latest APK, AAB, SHA-256 copy, signer fingerprint, install steps and controls preview. Fully responsive, keyboard accessible, reduced-motion aware.
- **Images:** 17 clean captures (2400×1080 on the dev machine, git-ignored under `docs/screenshots/hd/`) are converted by `python3 scripts/optimize_web_images.py` into ~1.3 MB of committed WebP derivatives in `docs/screenshots/web/`; website verification captures live in `docs/web/`. Details in `web/README.md`.
- **Deploying:** `.github/workflows/pages.yml` runs `npm ci && npm run build` and publishes `web/dist` to the `gh-pages` branch on every push to `master` that touches the site or release; GitHub Pages serves that branch. The build uses `base: './'`, so it also works from any static host or sub-path.

![Web showcase](docs/web/hero.webp)

---

## 2. Controls

The overlay is semi-transparent and touch-through outside its buttons.

| Area | Control | Behaviour |
|---|---|---|
| Top-left | Brand / effect card | Effect name, family, one-line technical description |
| Top-right | Live HUD | Real FPS, gyroscope magnitude (rad/s), acceleration magnitude (m/s²), yaw/pitch, Color Story name + auto-cycle arrow, pulsing beat dot, audio source/level/bass/mid/high line, and four Alchemy energy bars: **HEAT, MASS, FLOW, LIGHT** |
| Bottom row 1 | `◀` / effect chips / `▶` | All 17 effects: numbered carousel with auto-scroll; chips are directly tappable |
| Bottom row 2 | `FLAT` `VR` `360°` `DOME` | Output modes (see §5) |
| | `PALETTE` | Cycles the 12 Color Stories manually and switches Auto Palette off |
| | `AUTO TOUR` | Advances through all 17 effects every 8.5 s |
| | `MOTION ON/OFF` | Enables/disables sensor modulation and gyro camera follow; drag-look still works |
| | `AUDIO: SYNTH/MIC/FILE` | Cycles audio input: built-in synth clock → microphone FFT → pick a music file (SAF picker) → back to synth. Requests the optional `RECORD_AUDIO` permission once; with FILE, taps open the system audio picker |
| | `SCENES` | Opens the world-space 3D scene menu panel with 17 thumbnails and live settings (flat touch mode, or stereo gaze + touch in VR) |
| | `CONTROLS` | Toggles the scrollable live-controls drawer (includes `SYNTH` / `MIC` / `FILE` audio buttons) |
| | `RESET` | Resets drag yaw/pitch, re-centres on the latest sensor orientation, resets energy buffers |
| | `HIDE` | Hides the entire UI. Tap the canvas to bring it back |
| Canvas | Click / tap | **Recentres the camera:** clears drag-look yaw/pitch offsets and snaps forward to the current sensor orientation (or neutral forward without sensors). Energy buffers and nozzle state are preserved. A bare-canvas tap while the UI/menu is hidden also reveals it and recentres. |
| Canvas | Touch & drag | First-person look (yaw/pitch offsets) + nozzle/pointer input. Hold = trigger burst (Heat/Light + shader pointer + swarm bursts). Movement beyond tap slop or >380 ms is treated as a drag/hold, not a click. |
| Controls drawer | Seven sliders | Time Dilation 0.01–2×, Motion Reactivity 0–2, Bloom intensity 0–2, Bloom threshold 0.2–1.6, Exposure −1.5..+1.5 EV, Fader 0–100 %, VR lens distortion k 0–0.4 |
| | `MIRROR` `DEPTH` `LUT` `AUTO PAL` | Toggle the post-process modules / palette auto-cycling |
| | `LUT: JEWEL/EMBER/GLACIER` | Cycles the three procedural LUT looks (and enables LUT) |
| | `MIRROR: 2×2` → `4×2` → `3×1` → `1×3` | Cycles mirror-fold presets |
| | `FADE: BLACK/WHITE` | Chooses the Fader overlay colour |

### World-space 3D scene menu (flat + VR)

Entering `VR` (or pressing `SCENES` in flat mode) opens the **3D scene menu panel** immediately: all 17 scenes as thumbnails, audio source buttons, palette previous/next, motion toggle and live settings (time dilation, motion gain, bloom, exposure, fader, lens distortion, mirror, depth, LUT, auto palette, fade white, plus `RECENTER`, `FLAT/VR` and `CLOSE`). The UI is painted into an 800×720 bitmap and uploaded to a Vulkan texture. Instead of an Android overlay, the post shader ray-casts a textured quad **fixed in the 3D world** (anchored in front of the viewer at open/recentre, not head-locked), using each eye's camera projection and the same barrel pre-distortion (`vrWarp`, lens k) as the scene. The panel therefore gets true perspective, per-eye stereo IPD parallax and lens-matched curved edges, and is composited after grading/tonemapping with premultiplied alpha so labels stay crisp while the scene remains visible around it. In VR, the native renderer intersects the head forward ray with the panel plane and returns panel UV hit coordinates for the reticle, hover and dwell (~1.1 s, 650 ms lockout, 8 px hysteresis + 18 px edge snap); turning your head sweeps the panel under the reticle. `RECENTER` re-anchors the panel to the current view; looking off-panel for 2.6 s re-anchors automatically; mode changes re-anchor for the new FOV. Touch is converted through the same projection, eye offset and inverse lens warp in both eyes (`pickMenu`), and tapping outside the panel re-centres it. Scene cards close the panel and reveal the clean stereo view; settings apply live. In flat mode the same world-space panel floats over the VJ scene and is touch ray-picked directly. Tap the canvas once in VR to reopen the 3D menu; use `FLAT` to leave VR. Devices without a rotation-vector sensor fall back to touch selection (`NO HEAD TRACKING · TOUCH TO SELECT`).

---

## 3. Effects — every report family and all ten frontiers

The app exposes 17 switchable effects. Core indices 0–6 cover the report's confirmed/supported effects families in a hybrid mesh + ribbon + GPU-sprite scene; indices 7–16 implement the ten proposed Creative Frontiers (G.1–G.10) from Appendix G, including the G.10 capstone.

| # | Effect | Report basis | What is actually rendered |
|---|---|---|---|
| 01 | **Lotus Mandala** | Fractal/mandala structures, lotus petals, unfurling/morphing, stroboscopic modulation, trails, swarms, Color Stories (§10, Appendix E cards A1–A4, B1–B4) | Instanced low-poly petal mesh (4 rings: 13/9/7/5 petals + 6 crystals), folding/unfolding animation, 2 additive pattern-ribbon layers, masked GPU orbit/ambient sprites, equirect Zome sky |
| 02 | **Helix Spirals** | Particle spirals / helical flows, trails, unfurling, GPU vector-field swarms | 52 helix-wrapped petals/crystals, 3 ribbon layers (conical helix, S-banner, Lissajous tendril), 3 sprite swarms (helix, tendril trail, ambient) |
| 03 | **Flowing Ribbons** | Ribbon particles = Pattern Brushes: X-axis tiling, RGB=XYZ data, Color Story remap, 1-bit alpha from max(R,G,B), up to 3 layers (§6.3, §8.3) | Three CPU-tessellated 144-segment ribbon strips sampling three procedurally generated RGB=XYZ pattern textures; fragment shader discards below threshold (1-bit mask), remaps squared channel weights to palette stops, additive composition with bloom |
| 04 | **Swarm Vortex** | GPU sprite particles ("Swarm"), 1-bit masked sprites, vector-field advection, high spawn rates (§6.4) | Vertex-shader-simulated GPU sprites: 820 orbital particles in two counter-rotating vortices + bridge stream, plus 150 ambient particles. Six procedural 1-bit sprite shapes (petal, 5-point star, ring, diamond bokeh, clover, streak), additive blending, zero CPU particle arrays |
| 05 | **Zome Portals** | Layered spherical environments (Zomes), spherical-window materials, portal/window worlds, Zome-like occlusion (§8.6, §9.6) | Full-screen stage shader: concentric Zome halo + five hexagonal portal windows (ocean dusk, canyon strata, aurora sky, emerald forest, prism cavern), each evaluating a separate procedural world with glass highlight, gilded frame, corner sigils |
| 06 | **Alchemy Pulse** | Alchemy Heat/Mass/Flow/Light buffers, beat-locked pulsing and energy-driven geometry (§7.8, §11.5) | Four glowing elemental arms + plumes + orbs driven by the live energy buffers, beat rings, hex sigil, overlaid with a 12+8 petal rosette, 24 crystals, 3 ribbons and 4 sprite layers whose glow, scale and colours follow the buffers |
| 07 | **Chromatic Breath** (G.1) | Curl-noise chromofluid: pulsed dye jets, stream-function noise, bounded vortices, density→light, sparkles, nozzle flare | Fragment back-trace through 3 analytic divergence-free stream-function modes + 3 bounded vortices, 5 semi-Lagrangian steps, 4 dye channels remapped to palette colours, hot-core threshold, nozzle flare, cell sparkles |
| 08 | **Turing Bloom** (G.2) | Gray–Scott reaction–diffusion on petals (D_A=1, D_B=0.5, f=0.0545, k=0.062, 9-point Laplacian, 12 seeds), 5 petal rings, embossed relief, aura | Live CPU Gray–Scott field (128², pre-grown 1,600 steps, continued each frame; f/k modulated by sensors/signals), uploaded to a GPU texture. Stage shows an 8-lobed aura with palette-mapped inhibitor/ridge bands and a 35-petal 5-ring rosette (11/9/7/5/3) sampling the RD texture with gradient relief & glassy membrane shading |
| 09 | **Cymatic Corolla** (G.3) | Chladni nodal-line plate, three modes (1,5)/(2,5)/(3,6), granular grains settling, palette per mode | Lacquer disc with micro-grooves, double rim, tick marks; three Chladni modes weighted by signals + energies + beat; vivid nodal lines; cell-hash granular sand following each nodal set; loose grains; bloom halo |
| 10 | **Lumen Roots** (G.4) | Space colonisation, attractor cloud voting, branch growth, pipe-model thickening, terminal/petal blossoms | CPU space-colonisation tree (7 clusters × 86 attractors + 10-node initial trunk, 810 nodes / 809 segments / 413 blossoms), incremental growth over a 15 s cycle, additive calligraphic branch mesh with tapering widths and sway, radial blossom sprites, stage mist/light shafts/ghost attractors |
| 11 | **Mycelial Choir** (G.5) | Physarum stigmergic agents, 3-point sensing, ±0.45 rad turns, 4.2 deposit, 60 % nine-point diffusion + 40 % old, 0.91 decay, four food/voice sources | Live CPU Physarum: 16,000 agents on a toroidal 288×162 trail field, pre-run 240 steps then stepped each frame by Time Dilation; R-channel trail texture sampled by stage shader with three-zone colour ramp, fine exploratory web, vein glow, nutrient pulses and four pulsing voice orbs |
| 12 | **Prism Splat Blossom** (G.6) | 3D rosette of anisotropic Gaussian splats, five petal rings, projected, depth-sorted, alpha-composited radiance | 4,390 procedural 3D splats (17×5 per petal × 45 petals + cores + 520 sparkles). Each frame: rosette rotation/tilt/breath transform, per-splat palette colour, CPU back-to-front sort per view, premultiplied-alpha Gaussian kernels in an instanced splat pipeline; sparkle layer via sprites |
| 13 | **Einstein Corolla** (G.7) | Point-mass lens equation β = θ − θ_E² θ/|θ|², primary/secondary images, shadow, photon ring, chromatic dispersion, sheared accretion stream, painted sky | Per-pixel inverse lens map; painted mandala sky sampled fully in green and with a lightweight dispersed variant in red/blue; black shadow, double photon ring, warm halo, rotating sheared elliptical stream; lens centre follows drag; mass/energy/beat modulate θ_E and dispersion |
| 14 | **Parallax Zome** (G.8) | Three depth layers with disparity 0.12/0.52/1.0, sheared views, refocus aperture blur, 8×6-style light-field presentation, filmstrip | Refocused lake landscape built from a far twilight sky with stars, cloud bands, segmented sun mandala, layered ridge silhouettes, misted shoreline and ripple lake; a mid layer of faceted floating Zome islands, a crisp gold-rimmed 8/12-fold rosette mandala, satin ribbons and orbs; and a near layer of compact corner leaves with veins and aperture-softened bokeh. All layers shear with pointer/motion/audio parallax; bottom 8 rounded light-field cards with accurate per-view framing and a bright active-cell frame/halo |
| 15 | **Dreamweave** (G.9, procedural approximation) | Style-injected re-imagining: content/condition/style stages, swirl warp, five-stop jewel palette, irises, star flecks, edge glow | Two-pass swirl/domain warp of a storybook dusk scene (sky, clouds, sun, ridges, lake, tree, blossoms), five-stop Color Story transfer, edge/structure lock, iris rosettes, star flecks, ornamental swirl strokes, canvas grain and vignette. **Procedural only — no neural network**, clearly labelled in-app |
| 16 | **Aurora Mycelium** (G.10 capstone) | Shared-field capstone composing ink clouds, RD aura, cymatic stage, Physarum veins, luminous tree, pulse dust, shared bloom/grade | Stage shader composites a dimmed Chromatic Breath, live RD aura, perspective Chladni stage/glint, Physarum ground network (second traversal texture) and drifting bokeh; over it the CPU space tree (mostly grown) with warm blossoms, petals/crystals, and sprite dust layers. All share the Color Story, clock, energies and post chain |

### Other report elements also implemented globally

- **Color Story system:** 12 palettes × 5 linear HDR colours; shaders address them via `pal(t)` / `palCyc(t)`; CPU geometry uses the same palette; at runtime palettes cross-fade over 0.85 s. Auto Palette advances every 8 beats (4 s at 120 BPM), or cycle manually.
- **Pattern brush materials:** actual RGBA textures with R/G/B as independent XYZ-style data channels; shader squares/normalises them into palette positions and derives 1-bit alpha from `max(R,G,B) >= threshold` with `discard`.
- **1-bit masked GPU sprites:** hard-thresholded procedural shapes in the fragment shader, additive blending, no translucent sorting.
- **Masked meshes vs. transparent overlays:** petals/crystals use depth-tested masked geometry; splats use sorted premultiplied blending.
- **Control Signal vocabulary:** A / A1 (bass/beat) / A2 (mid) / A3 (treble) and MOD / MOD1 / MOD2 / MOD3 LFOs (periods 4/8/8/16 beats, MOD2 inverted MOD1); 120 BPM clock with beat phase and decaying beat pulse.
- **Time Dilation:** clamped 0.01–2.0 matching the report's documented range (`dt_sim = dt_real × D`), scales simulation time, RD/Physarum stepping, clock/beat, particle phases and lifetimes. At 0.01×, integer-stepped systems hold their current state while continuous shader animation nearly freezes (up to 100× slower).
- **Alchemy buffers:** Heat from velocity, Mass from reversal detection, Flow from smoothness, Light from interaction/beat. Bars are shown in the HUD and consumed by stage/geometry shaders.
- **Post-process chain:** Bloom (soft-knee threshold + two-level Gaussian chain at 1/4 and 1/16 scene resolution), Exposure (EV), Depth (linearised 5-stop quantised palette grade), LUT (three procedural looks: Jewel/Ember/Glacier), Fader (black/white overlay), Mirror (folded X/Y tiling with opacity, offsets, presets), ACES tone mapping, vignette, grain and fast gamma-2.0 output encoding.
- **Output:** Flat/VJ, stereo VR, 360° equirectangular and fulldome.

---

## 4. Sensors & motion model

`SensorController` registers four listeners at `SENSOR_DELAY_GAME`:

1. **Rotation vector** (`TYPE_ROTATION_VECTOR`, fallback `TYPE_GAME_ROTATION_VECTOR`): `getRotationMatrixFromVector`, then `remapCoordinateSystem` into the current display rotation (landscape `AXIS_Y / AXIS_MINUS_X`, etc.).
2. **Gyroscope**: raw rad/s vector → magnitude + reversal detector.
3. **Accelerometer**: raw m/s² → gravity deviation when shaking/tilting (also fallback motion signal).
4. **Linear acceleration**: proper acceleration when available.

Samples are throttled to ≤ ~60 Hz across JNI (`NativeBridge.setSensors`), only after a real rotation sample exists.

Native side (`vulkan_renderer.cpp`):

- First real rotation matrix defines an **aligned world frame** (`alignRight/alignUp/alignFwd`); every subsequent sample is mapped into that frame and smoothed with an exponential filter (`1 − e^(−14 dt)`). Initial camera = identity basis looking at `-Z`, `+Y` up, so the scene stage is always framed at launch.
- Projection uses Vulkan clip space (Y flip, depth 0..1). Camera drag offsets apply yaw around `+Y` and pitch around camera right, then feed both eyes.
- **V** (nozzle velocity Alpha): `0.05 + motionGain × (0.62·min(gyro/3,1) + 0.55·min(linAcc/8,1) + 0.30·touch + 0.22·drag)`, clamped 0..1.
- **Reversal**: dot product of successive gyro/linear vectors; negative dot accumulates **Mass**.
- **Smoothness**: inverse of gyro jerk; feeds **Flow** with V.
- Energy buffers use leaky integration so idle values sit near 0.15–0.45 and motion/touch/reversal push bars toward 1.0, then decay.
- All values are visible live in the HUD; the sensor toggle switches off both head tracking and motion contribution while retaining drag look.
- Gyro rotation is also the basis of the VR head-look: the same smoothed basis drives left/right eye cameras (IPD 0.064 m, ±0.032 m along camera right, 84° vertical FOV per eye).

### Live audio input (microphone or picked music file)

`AudioAnalyzer` provides two real audio sources and forwards five normalised values `{level, bass, mid, treble, beat}` to native via `NativeBridge.setAudio(...)` at capture rate (the native renderer times packets out after 0.75 s of silence and falls back to the synth clock):

1. **Microphone (`MIC`)** — `AudioRecord` at 44.1 kHz mono PCM16 (`VOICE_RECOGNITION` source with `MIC` fallback) on an audio-priority thread. A 1024-point Hann-windowed radix-2 FFT splits energy into bass (28–180 Hz), mid (180–1800 Hz) and treble (1.8–9 kHz); RMS gives level; a bass-flux gate with a 170 ms refractory produces the beat envelope. Runtime `RECORD_AUDIO` permission is requested when you choose mic or file analysis.
2. **Picked music file (`FILE…`)** — `ACTION_OPEN_DOCUMENT` (`audio/*`) opens the system picker; `MediaPlayer` loops the track through media audio attributes while Android `Visualizer` supplies waveform RMS and FFT magnitudes (interleaved bins at the player's audio session) for the same band mapping. `Visualizer` reports sampling rate in milliHertz on Android, so the analyser normalises it to Hz and sets `SCALING_MODE_NORMALIZED`. No storage permission is needed.

Native `updateAudioInput()` smooths the packet (fast attack, slower release). While audio is live it overrides the synthesised beat pulse with the onset/bass envelope, adds audio drive to **V** and the four Alchemy energies, and replaces the synthetic **A/A1–A3** and **MOD** signals with music-driven values; `synth` (120 BPM) remains the default and automatic fallback when no audio source is active. Audio stays entirely on-device; the app has no INTERNET permission.

### Music tuning — every effect reacts to bass, mid and high

The shared UBO carries curved live bands in `u.audio` (`x = bass, y = mid, z = high, w = level`) and `u.audio2` (`x = beat, y = live`). All 17 effects tune their own parameters from these bands (in addition to the global A/A1–A3/MOD/energy coupling), so every scene visibly reacts to low, mid and high frequencies:

| Effect | Bass tunes | Mid tunes | High tunes |
|---|---|---|---|
| 01 Lotus Mandala | ring expansion, spin rate, crystal orbit | petal tilt/twist, palette offset | crystal size/glow, sky & sprite sparkle |
| 02 Helix Spirals | helix radius, geometry ribbon width | spiral rotation speed, ribbon wave amplitude | axial stretch, petal/crystal/sprite scale & glow |
| 03 Flowing Ribbons | ribbon width, pattern scroll, orbit radius | ribbon wave/shear, colour weave | weave speed, 1-bit threshold, sparkle accents |
| 04 Swarm Vortex | vortex radius/centre spread | swirl/bridge angular speed | depth spread, sprite size & glow |
| 05 Particle Fields | drift amplitude/field scale | lateral sway, colour/size breathing | sparkle size, twinkle intensity |
| 06 Zome Portals | portal scale, halo/backdrop breathing | inner-world turn/speed, palette | frame/sigil glow, glass highlight, stars |
| 07 Alchemy Pulse | arm width, ring radius, rosette breathing | arm rotation, swirl speed, hue flow | orb size/glow, crystal glints, sparks |
| 08 Chromatic Breath | dye band width/zoom, nozzle | curl/swirl speed, hue drift | flare, fine filaments, sparkle density |
| 09 Turing Bloom | RD aura zoom/radius, RD feed/growth | lobe rotation, pattern scroll, palette | ridge/gloss/emboss, petal highlight |
| 10 Cymatic Corolla | disc radius, Chladni mode 1 weight | mode 2 weight, vibration speed/rotation | mode 3 weight, grain density, ticks/shimmer |
| 11 Lumen Roots | horizon pulse, tree growth/width/glow | mist speed, light-shaft sway, branch sway | attractors, blossoms, branch/mist shimmer |
| 12 Mycelial Choir | vein threshold/width, voice halo | pulse speed, colour ramp/web | nutrient pulses, spores, voice cores |
| 13 Prism Splat Blossom | rosette breathing/scale, ring radius, opacity | rosette rotation/tilt, hue shift, backdrop swirl | splat kernel/core, star density, sparkles |
| 14 Einstein Corolla | Einstein radius/photon ring size | accretion rotation, lensed-sky zoom | dispersion, ring thinness, star dust |
| 15 Parallax Zome | parallax shear, aperture, zoom | focus speed, layer/bokeh sway, palette | layer sharpness, active frame glow, stars |
| 16 Dreamweave | swirl warp amplitude, iris scale | clean→dream blend, palette flow | ornamental strokes, star flecks, edge glow |
| 17 Aurora Mycelium | cymatic modes, aura/ground breathing, tree growth | Chromatic Breath/mycelial pulse, tree sway | stage lines, vein sparkle, bokeh, petals |

Audio drive uses a `pow(v, 0.65) × 1.15` response curve; Alchemy buffers stay dynamic instead of pinning at 1.0, and audio-driven bloom/Control Signal A and layer brightness are balanced so loud music stays coloured and detailed rather than washing out.

---

## 5. Output modes (and VR details)

| Mode | Implementation |
|---|---|
| **Flat / VJ** | One camera, 64° vertical FOV (≈ 108° horizontal at 20:9), FOV-aspect-corrected. Drag/sensor look, glass HUD and the world-space 3D scene menu panel. |
| **VR** | Two viewports rendered into a stereo HDR target (`2 × per-eye width × height`), each eye at half swapchain width (per-eye aspect 1.11 at 20:9) and offset by IPD along camera right, VR FOV 84°. Each eye's optical centre is shifted inward from the screen half centre to the nominal viewer-lens IPD (62 mm) using the display's physical DPI, so the stereo pair stays fusible on wide modern phones instead of diverging past the lenses. Post shader applies per-eye **barrel lens pre-distortion** (`k` slider, default 0.17, with quartic term), **chromatic aberration** (R/B sampled with k×0.93/1.075), lens-edge fade/vignette and grain. All 17 effects share the per-eye camera: geometry scenes use `viewProj`/camera basis, and the 12 procedural stage scenes ray-cast the per-eye view ray onto a world-space stage plane at `z = -2.65`, so head tracking and stereo parallax work everywhere. Entering VR opens the **world-space 3D scene menu** — a stereo-parallax Vulkan panel lens-warped with the same `vrWarp` mapping (17 thumbnails + live settings, gaze/dwell + touch) — and closes to a clean SBS view. Suitable for a phone-in-Cardboard style viewer with gyro head-look. |
| **360° equirectangular** | Scene captured into a 6-layer HDR **cubemap array** (faces: +X, −X, +Y, −Y, +Z, −Z with explicit bases). Post shader selects a face by dominant direction component and computes face UV with the matching basis, so it does not depend on driver cubemap face conventions. 2:1 frame letterboxed into the window; `u = θ/2π + ½`, `v = ½ − φ/π`, matching Eq. (eq:equirect) of the report. Orientation follows sensors/drag; Mirror applies to the equirect coordinates. |
| **Fulldome** | Same cubemap capture reprojected as an **equidistant azimuthal 180° dome master**: `r = |c|`, `θ = r·90°`, azimuth from screen angle, zenith = camera forward, horizon = rim. Circular 180° dome inside the square window with black surround and rim glow. |

Software Vulkan (SwiftShader/llvmpipe/Emulator) is auto-detected: cube faces drop from 256² to 128² and the internal scene resolution scales adaptively per effect (heavy/medium/geometry tiers), while physical GPUs use the higher-quality tiers. The post pass always runs at the full swapchain resolution, keeping UI and colour grading crisp.

**Scope note:** "VR" here is native phone-HMD stereo (side-by-side + lens pre-distortion + IMU look), not OpenXR. There is no PC tether/HMD runtime integration.

---

## 6. Architecture & files

```
app/src/main/cpp/
  math3d.h            vectors, column-major Mat4, Vulkan perspective/lookAt, CameraBasis
  effects.h/.cpp      GrayScott, Physarum, SpaceTree, SplatRosette, Zome/pattern texture generators
  vulkan_renderer.h   public C++ API used by JNI
  vulkan_renderer.cpp Vulkan instance/device/swapchain, render passes, pipelines, descriptors,
                      offscreen HDR targets + cubemap, CPU simulation stepping, geometry builders,
                      per-frame UBO plan, 360/dome capture, world-space 3D menu texture/pose/raycast,
                      adaptive resolution, stats
  native_bridge.cpp   JNI entry points (surface, resize, effect, mode, palette, params, sensors, audio, pointer, menu state/texture/hit/pick, stats)
shaders/
  common.glsl         shared 544-byte UBO layout (incl. world-space menu plane + audio bass/mid/high/beat bands), palette helpers, hashes, noise/fbm, equirect helpers
  fullscreen.vert     full-screen triangle
  sky.frag            equirect Zome texture (1024×512) + linearise + procedural twinkling stars
  stage.frag          all 12 stage effects, ray-cast onto a world-space stage plane with per-eye camera rays; compiled with -DSTAGE_EFFECT=5..16
  mesh.vert/.frag     instanced petal/crystal mesh; standard palette path + GrayScott RD embossed path
  ribbon.vert/.frag   pattern-brush RGB=XYZ → palette remap + 1-bit alpha discard + additive glow
  sprite.vert/.frag   vertex-shader GPU particle simulation (6 variants), procedural 1-bit shapes
  splat.vert/.frag    instanced anisotropic Gaussian splat pipeline (premultiplied alpha)
  glowline.vert/.frag additive soft branch quads + radial blossom quads for the space-colonisation tree
  bright.frag/blur.frag soft-knee threshold + separable 9-tap Gaussian for the two-level bloom chain
  post.frag           final composite: flat/VR lens warp + world-space 3D menu quad ray-cast (postFlat / postCube)
app/src/main/assets/shaders/   compiled SPIR-V (stage5..16, postFlat, postCube, etc.)
app/src/main/java/com/amazingvr/app/
  MainActivity.java    lifecycle, immersive mode, state, params, auto tour, palette, sensor bridge
  ControlOverlay.java  programmatic glass UI: cards, carousel, mode/tool rows, HUD, energy bars, beat dot, controls drawer
  SensorController.java sensor registration + display-rotation remapping + 60 Hz JNI throttle
  VulkanView.java      SurfaceView + JNI surface lifecycle + pointer capture
  NativeBridge.java    JNI declarations (surfaces, sensors, audio bands, pointer, menu state/texture/hit/pick, stats)
  AudioAnalyzer.java   microphone AudioRecord + FFT; MediaPlayer + Visualizer for picked files
  SceneMenuOverlay.java paints the 800x720 menu UI bitmap, uploads it to the Vulkan 3D panel texture, and handles gaze/dwell/touch activation
app/src/main/assets/thumbs/  17 WebP scene thumbnails packaged for the menu
.github/workflows/           release.yml (GitHub Release APK) + pages.yml (build → gh-pages → Pages)
scripts/build_shaders.sh     GLSL → SPIR-V compiler (per-effect stage variants, two post variants)
scripts/publish_release.sh   build + verify + stage amazing-v1.4.2.apk / amazing-latest.apk / amazing-v1.4.2.aab
scripts/optimize_web_images.py  HD PNG captures → WebP derivatives for the Vue site
releases/                    amazing-v1.4.2.apk, amazing-latest.apk, amazing-v1.4.2.aab, SHA256SUMS, RELEASE_NOTES.md (committed)
docs/screenshots/            emulator captures (1600×720 originals, web/ WebP derivatives; hd/ local only)
docs/web/                    Vue site preview captures (desktop + mobile)
keystore/, keystore.properties  release signing key + credentials (git-ignored — back up privately)
web/                         Vue 3 + Vite showcase & download site (see web/README.md)
  src/                       App.vue, components, data/effects.js, styles, utils
  scripts/sync-assets.mjs    copies WebP screenshots into public/, verifies release hashes, writes release.json
  public/                    generated media/downloads + favicon (git-ignored)
  dist/                      static production build (git-ignored; npm run build)
```

### Frame graph (per frame)

1. Wait fence, acquire swapchain image, advance `simTime` by `dt × Time Dilation`, update sensors/energies/signals/palette and the world-space 3D menu pose/hit (when open).
2. Step CPU simulations for the active effect (Gray–Scott 0–5 substeps; Physarum 0–4 agent steps); stage trail/RD pixels.
3. Rebuild CPU geometry: mesh instance buffer, 3 ribbon meshes, tree lines + blossoms; prepare/sort splat instances per view.
4. Record command buffer:
   - copy the menu UI bitmap to its Vulkan texture when changed, and copy RD/trail textures (staging buffer → textures with barriers) only when needed;
   - **Flat/VR:** render scene HDR target (sky/stage → meshes → ribbons → splats → glow lines → sprites) → 6 bloom passes (1/4 and 1/16 res) → postFlat to swapchain (lens warp + world-space menu panel ray-cast);
   - **360/Dome:** render six cube layers (rpScene, per-face viewProj and basis) → postCube → swapchain.
5. Submit (binary semaphores, one frame in flight, FIFO present), update stats.

All GPU scene pipelines share 12 UBO slots (stride aligned to `minUniformBufferOffsetAlignment`, 544 B struct including the world-space menu and audio band fields); per-view transforms are uploaded before recording so stereo/cube views never overwrite each other's data. Descriptors use dedicated layouts for UBO-only, UBO+1 texture, UBO+2 textures and the seven-binding post set (UBO + scene + 2 bloom levels + depth + cube array + menu texture). Offscreen bloom/scene/depth targets and pass descriptor sets are recreated on resize or tier change; cube targets persist.

### Evidence & honesty notes

- Core effects follow the report's documented mechanisms (pattern RGB→Color Story→palette, 1-bit mask, sprite types, Zome layers, post-process parameters). Where the report marks implementation detail as unknown, this app chooses a clean, working implementation and does not claim it is the original application's private code.
- G.1–G.10 are explicitly *proposed* in the report, not features documented in the original application. This app implements them as real-time prototypes; **Dreamweave** is the procedural approximation described in Appendix G.9 and performs no neural inference.
- **Music reactivity:** `SYNTH` mode synthesises A/A1–A3 from the BPM clock, beat pulse and motion/energy state; `MIC` and `FILE` modes replace those synthetic bands with live on-device FFT analysis (level, bass, mid, treble and bass-onset beat). The analysis is an approximation tuned for visual response, not a calibrated audio meter; `Visualizer` capture rate is device-dependent, and no OSC/network inputs are implemented. Audio never leaves the device and no INTERNET permission is requested.
- **Sensors:** a phone/emulator rotation-vector + gyro + accelerometer stack replaces VR controller wands; drag/pointer input stands in for nozzle/trigger. The sensor model still maps to V/Reversal/Smoothness/Alchemy exactly in spirit with the report's gesture parameter vocabulary.
- **Performance:** the emulator is a CPU SwiftShader Vulkan device. Real numbers printed in HUD/logcat (`perf effect=… fps=…`) on the shared test host were roughly 9–14 fps for lighter effects and 4–9 fps for the heaviest frontier effects at the software tiers; physical Vulkan GPUs use 0.72–0.86 internal render scales and native hardware rasterisation. The adaptive software tiers are deliberately conservative so sensors, controls and VR modes remain usable under emulation.

---

## 7. Verified release build

- Offline release build via `./scripts/publish_release.sh` (`./gradlew --offline assembleRelease bundleRelease`) → `BUILD SUCCESSFUL`.
- `apksigner verify --verbose --print-certs` → Verifies, APK Signature Scheme v2 true, RSA 4096, 1 signer, certificate DN `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`, cert SHA-256 `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`.
- `zipalign -c 4` → OK. Manifest has no `debuggable` attribute; `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.4.2`, versionCode `10`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only the optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so`, 28 compiled SPIR-V shaders and 17 WebP scene thumbnails (`assets/thumbs/`); asset scan confirms no legacy branding strings remain.
- Byte-identical check: `amazing-v1.4.2.apk` and `amazing-latest.apk` share SHA-256 `2e078db41588c9ad62c373879aaf517c71412c217913c0755f3b4d4356c4a0a2`; `SHA256SUMS` also lists the signed `amazing-v1.4.2.aab` (`63b280ba494029e353bb796c4685125151fb144c0b87e2bea9d4b0ee78951980`).
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080 @ 420 dpi) for v1.4.2: signed release installed; stereo VR eye images shift inward ~87 px to align each eye optical centre with the 62 mm viewer-lens IPD, and the 3D menu panel plus gaze/touch picking follow the same offset. Prior v1.4.1 verification: signed release installed; redesigned effect 14 (Parallax Zome) verified in flat mode with UI hidden and in stereo VR; filmstrip shows 8 rounded cards with the active frame following pointer; layered parallax and water ripples render cleanly. Prior v1.4.0 verification: injected band tests at frozen `simT` across all 17 effects confirmed independent visual response to bass-only, mid-only and high-only profiles; audio-level balancing retested; v1.3.1 verification covered per-eye VR aspect, all 17 VR scenes, stereo parallax and head-look. Microphone/file audio pickers remain compile/manifest-verified; the file FFT milliHertz sampling-rate bug was fixed; live microphone/music playback was not audible on the headless emulator.
- Release artifacts: `releases/amazing-v1.4.2.apk`, `releases/amazing-latest.apk`, `releases/amazing-v1.4.2.aab`, `releases/SHA256SUMS`, `releases/RELEASE_NOTES.md` — attached to GitHub Release `v1.4.2`.

## 8. Earlier debug verification log (performed on `emulator-5554`)

- Installed and launched APK; Vulkan instance/device initialized on `SwiftShader Device (Subzero)`, Vulkan 1.3.0, `R16G16B16A16_SFLOAT` HDR target, D32 depth; swapchain 1600×720.
- All 17 effects were selected via the carousel; each rendered, and logcat confirmed `effect -> N` transitions. Clean captures for the creative effects are in `docs/screenshots/`.
- HUD verified: sensor labels `ROT+VEC · GYRO · ACCEL · LINEAR`; yaw/pitch, gyro/acc and energy bars update live.
- Sensor test: setting emulator gyroscope to 2.2 rad/s + tilting gravity/magnetic field changed HUD to `GYRO 2.2 / YAW +21°`, camera rotated, heat rose; reversing gyro to −2.4 and shaking acceleration produced `MASS 0.56`, `ACC 11.2`, demonstrating reversal detection and motion modulation.
- VR: stereo split-screen with per-eye projection, IPD, barrel pre-distortion, chromatic fringes; auto-hide produced a clean SBS frame; canvas tap restored the UI. v1.3.0 added the world-space 3D scene menu panel; v1.3.1 fixed the per-eye aspect and made every stage scene camera/stereo-aware; v1.4.0 adds per-effect bass/mid/high tuning across all 17 scenes; v1.4.1 redesigns Parallax Zome; v1.4.2 aligns each VR eye image with the viewer lens centres for binocular focus.
- 360° and fulldome: rendered from the 6-face cubemap capture and reprojected correctly (screenshots `20_output_360_equirect.png`, `21_output_fulldome.png`).
- Controls: sliders update labels & native params (Time Dilation drag verified at 0.43×); `MIRROR`, `DEPTH`, `LUT` toggles visibly fold and grade the frame; `PALETTE` cycles Color Story and disables auto-cycling; `AUTO TOUR` advanced 0→1→2 effects automatically in logcat.
- `HIDE` / canvas-tap restores UI; `RESET` recentres camera and energies.
