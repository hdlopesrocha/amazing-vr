# Amazing — v1.3.0 Release

**Tag:** `v1.3.0`
**Package:** `com.amazingvr.app`
**Version:** `1.3.0` (versionCode `6`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.3.0

## What's new in v1.3.0 — world-space 3D scene menu

The scene browser is now a real **3D panel fixed in the world**, in the same spirit as Infinity Edge's
VR menu plane, instead of a flat 2D Android overlay:

- **World-space Vulkan panel.** The menu UI (17 thumbnails, audio, palette, motion, live settings,
  `RECENTER`, `FLAT/VR`, `CLOSE`, gaze reticle) is painted into an 800×720 bitmap and uploaded to a
  Vulkan texture. The post shader ray-casts the panel per eye through the same camera projection and
  lens pre-distortion (`vrWarp`, lens k) that drew the scene, so it has true 3D perspective, stereo
  IPD parallax and the same barrel-distorted shape/position as the world behind it — anchored in front
  of the viewer at open/recentre, **not head-locked**.
- **Crisp UI over the finished frame.** The panel is composited after tonemapping/grading/vignette
  using premultiplied alpha, so thumbnails, labels and the dwell ring stay legible while the scene
  remains visible around the panel (with a slight translucency inside it).
- **Native gaze ray-casting.** The renderer intersects the current head forward ray with the panel
  plane and returns panel UV hit coordinates (800×720 UI pixels) to Java. Turning your head sweeps the
  panel under the reticle; hold gaze on a card/button ~1.1 s (dwell ring fills) to activate. Focus
  keeps 8 px hysteresis + 18 px edge snap, 650 ms post-activation lockout, and re-anchors the panel in
  front of the current view after 2.6 s looking off-panel. `RECENTER` re-locks immediately; switching
  flat ↔ VR re-anchors for the new FOV.
- **Matched touch picking in both eyes.** Touch events are converted to panel UV with the same
  projection, IPD eye offset and inverse lens warp in the renderer (`pickMenu`), so tapping a visible
  card/button lands exactly where it is drawn in either eye; tapping outside the panel re-centres it.
- **Flat mode uses the same 3D panel.** `SCENES` draws the world-space panel floating over the VJ
  scene and touch ray-picks it directly; sensor/drag camera motion shifts the panel in space and tap
  outside re-centres. Works with or without a rotation-vector sensor (touch-only fallback).
- **No shader-pipeline hacks.** All scene pipelines share an expanded 512-byte UBO (`menuCenterW`,
  `menuRight`, `menuUp`, `menuNormal`, `menuMisc` trailing fields) and the post set now binds a 7th
  descriptor (`uMenu`); the menu image is updated through a host-visible staging buffer with explicit
  transfer barriers. `libamazing.so` links `jnigraphics` to read Android bitmap pixels directly.

## Previously included in v1.2.x

- **v1.2.2 — tap-screen camera recentre.** A short click/tap on the 3D canvas clears drag-look
  yaw/pitch and snaps forward to the current sensor orientation (or neutral forward without sensors),
  preserving energy buffers and nozzle state. A bare-canvas tap in VR also opens the scene menu.
- **v1.2.0/1.2.1 — live audio reactivity and interactive scene browser.** Microphone `AudioRecord` +
  FFT, picked music file via `MediaPlayer` + `Visualizer`, 17 packaged scene thumbnails, live audio /
  palette / motion / post-process / lens settings, and optional `RECORD_AUDIO` only (no INTERNET).
- **All 17 effects and 4 output modes.** Flat/VJ, stereo VR (IPD, 84° FOV, barrel pre-distortion,
  chromatic aberration, vignette), 360° equirectangular and 180° fulldome via a 6-face HDR cubemap.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.3.0.apk` | Signed, zipaligned APK pinned to this release | 1,522,937 B (1.45 MB) | `944bae4e3af52975a31acb6cdcbd822ed592978546f7db45a58a95607557b951` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,522,937 B (1.45 MB) | `944bae4e3af52975a31acb6cdcbd822ed592978546f7db45a58a95607557b951` |
| `amazing-v1.3.0.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,291,611 B (1.23 MB) | `bf8c876b8983813beadc935acd2537d355f3298a67f7a0a16ba742b581c7276a` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.0/amazing-v1.3.0.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.0/amazing-v1.3.0.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.0/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.0/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/build_shaders.sh` regenerated all 28 SPIR-V binaries (GLSL 450 → `assets/shaders`).
- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.3.0 (6); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.3.0`, versionCode `6`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so`, 28 compiled SPIR-V shaders and all 17 WebP scene thumbnails under `assets/thumbs/`; no legacy branding strings.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080, signed release installed):
  - **Flat 3D panel:** `SCENES` opened the world-space panel floating over the live scene; tapping card 02 (`HELIX SPIRALS`) selected effect 1 and closed the panel.
  - **VR 3D panel:** entering VR opened the stereo panel with per-eye perspective/parallax and lens-warped edges; the gaze reticle sat on the panel and head rotation (driven through the emulator rotation-vector stack) swept cards beneath it; holding gaze on card 17 (`AURORA MYCELIUM`) activated effect 16 and closed the menu to a clean stereo view.
  - **Touch + controls in VR:** tapping card 05 in the right eye selected effect 4 (`PARTICLE FIELDS`); `RECENTER` kept the panel open and re-centred it; `FLAT/VR` switched back to flat and closed the panel; a bare-canvas tap in VR reopened the 3D menu.
  - Microphone/file audio pickers remain compile- and manifest-verified (not exercised with real audio on the headless emulator).
- `SHA256SUMS` entries for `amazing-v1.3.0.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.3.0.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.0/amazing-v1.3.0.apk
adb install -r amazing-v1.3.0.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.3.0.apk, amazing-latest.apk, amazing-v1.3.0.aab, SHA256SUMS
git add releases && git commit -m "release: v1.3.0" && git tag v1.3.0 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
