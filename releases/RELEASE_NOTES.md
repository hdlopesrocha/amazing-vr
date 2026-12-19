# Amazing — v1.2.1 Release

**Tag:** `v1.2.1`
**Package:** `com.amazingvr.app`
**Version:** `1.2.1` (versionCode `4`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.2.1

## What's fixed in v1.2.1 — VR menu focus

- **Lens-matched stereo VR menu rendering.** The VR scene menu is now drawn into an offscreen bitmap and mesh-warped per eye with the same barrel pre-distortion (`vrWarp`, lens k) used by the Vulkan post shader. Text, thumbnails, controls and the gaze reticle are sharp and geometrically aligned through phone-HMD lenses instead of a flat, distorted 2D overlay.
- **Gaze re-centring and drift handling.**
  - Opening the menu anchors the gaze reference immediately to the latest head pose (kept continuously, even while the menu is closed).
  - New **RECENTER** button in the menu header re-locks the reticle to the current head direction at any time.
  - Automatic re-centre after 1.4 s when the reticle is clamped at a screen edge over empty space (for example after moving/putting on the phone).
- **Easier aiming and stable focus.**
  - Gaze covers the full panel including the header buttons: ±32° yaw and ±22° pitch mapped across the complete menu.
  - 8 px focus hysteresis keeps a hovered item while the reticle jitters near its edge; items also accept a generous 18 px edge snap so the small +/- steppers and toggles are easy to lock onto.
  - Larger, brighter reticle and dwell ring; selecting a scene card closes the menu to the clean stereo view.
  - Touch fallback now inverse-warps touch coordinates to match the distorted rendering.
  - Devices without a rotation-vector sensor show `NO HEAD TRACKING · TOUCH TO SELECT` instead of an inactive reticle.
- **Verified interactively on Android 15 x86_64 emulator (SwiftShader Vulkan 1.3):**
  - Entering VR opens the warped per-eye menu with the reticle centred; gaze yaw/pitch readout updates live with sensor orientation changes.
  - RECENTER touch/gaze action resets orientation to 0°/0°; dwell (1.1 s) activates hovered controls (verified by gaze-toggle of `AUTO PAL`).
  - Touch selection on the warped thumbnail grid switched to Helix Spirals and closed the menu to a clean stereo VR view; tapping the canvas once reopened the VR menu.

## Included from v1.2.0 — audio reactivity and the interactive scene menu

- **Live audio-reactive effects — microphone or picked music file**
  - Touch **AUDIO** in the bottom toolbar or choose `SYNTH / MIC / FILE…` in the scene menu.
  - **MIC:** `AudioRecord` + on-device FFT extracts level, bass, mid, treble and bass-onset beat (optional `RECORD_AUDIO` runtime permission).
  - **FILE:** system file picker (`audio/*`) → `MediaPlayer` loops the track while `Visualizer` supplies waveform/FFT analysis for the same band mapping.
  - Audio bands and beat override the synthesised 120 BPM control signals, MOD sources, beat pulse and Alchemy energy buffers; without audio the synth clock takes over.
- **Gaze / touch scene menu with thumbnails and live settings**
  - 17 packaged WebP thumbnails, current scene highlight, audio source (`SYNTH / MIC / FILE…`), palette prev/next, motion toggle, time dilation, motion gain, bloom, exposure, fader, lens distortion, mirror, depth, LUT, auto palette, fade white, `FLAT / VR`, `RECENTER` and `CLOSE`.
  - Flat mode: touch-driven. Stereo VR: per-eye lens-warped rendering with head-tracked gaze cursor + 1.1 s dwell; touch fallback. Tap canvas once in VR to reopen the menu.
- **Optional manifest permission:** `android.permission.RECORD_AUDIO` only. Audio never leaves the device; no INTERNET permission.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.2.1.apk` | Signed, zipaligned APK pinned to this release | 1,511,429 B (1.44 MB) | `1cd6e0e0d42db32800b607e74a8588d985509ed51b19489776fac0c90d9532b8` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,511,429 B (1.44 MB) | `1cd6e0e0d42db32800b607e74a8588d985509ed51b19489776fac0c90d9532b8` |
| `amazing-v1.2.1.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,273,732 B (1.21 MB) | `57864d423caaa956c196947eb77ec3dbc3414f5a5d985717f7706f2c3299d292` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.1/amazing-v1.2.1.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.1/amazing-v1.2.1.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.1/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.1/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.2.1 (4); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.2.1`, versionCode `4`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so` and all 17 WebP scene thumbnails under `assets/thumbs/`.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080) covered VR menu focus: warped per-eye menu render, live gaze yaw/pitch response, RECENTER reset, 1.1 s dwell activation of a hovered control (`AUTO PAL`), touch selection of scene 02 → effect 1 in stereo VR mode with menu closed, and canvas tap reopening the VR menu.
- `SHA256SUMS` entries for `amazing-v1.2.1.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.2.1.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.1/amazing-v1.2.1.apk
adb install -r amazing-v1.2.1.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.2.1.apk, amazing-latest.apk, amazing-v1.2.1.aab, SHA256SUMS
git add releases && git commit -m "release: v1.2.1" && git tag v1.2.1 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
