# Amazing — v1.2.2 Release

**Tag:** `v1.2.2`
**Package:** `com.amazingvr.app`
**Version:** `1.2.2` (versionCode `5`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.2.2

## What's new in v1.2.2 — tap the screen to reset the camera

- A short click/tap on the 3D canvas now **recentres the camera**: drag-look yaw/pitch offsets are cleared and the view snaps forward to the current head/sensor orientation (or neutral forward when no sensor exists).
- Works with the UI visible, and on the first bare-canvas tap when the UI is hidden. In VR a bare-canvas tap still opens the gaze scene menu and also recentres the camera.
- Taps are distinguished from drags (movement slop + 380 ms limit), so drag-look and hold/nozzle bursts keep working. The tap recentre is separate from the `RESET` button: energy buffers and nozzle state are preserved (`RESET` still resets both camera and energies).
- Verified on Android 15 x86_64 emulator: drag changed the HUD to `YAW -030° / PIT +08°`, then one screen tap returned it to `YAW -000° / PIT -00°` while HEAT/MASS/FLOW/LIGHT continued live (`0.27/0.20/0.42/0.36 → 0.30/0.19/0.40/0.39`).

## What's fixed in v1.2.1 — VR menu focus

- **Lens-matched stereo VR menu rendering.** The VR scene menu is drawn into an offscreen bitmap and mesh-warped per eye with the same barrel pre-distortion (`vrWarp`, lens k) used by the Vulkan post shader, keeping thumbnails, controls and the reticle sharp and aligned through phone-HMD lenses.
- **Gaze anchoring and drift handling.** Opening anchors to the latest head pose; header **RECENTER** button re-locks to the current head direction; automatic re-centre after 1.4 s when the reticle is clamped at an edge over empty space.
- **Easier aiming and stable focus.** ±32° yaw / ±22° pitch spans the full panel; 8 px focus hysteresis plus an 18 px edge snap for small +/- steppers and toggles; larger reticle and dwell ring (~1.1 s); inverse-warped touch fallback; no-rotation-sensor devices show `NO HEAD TRACKING · TOUCH TO SELECT`.
- **Verified on Android 15 x86_64 emulator:** lens-warped per-eye VR menu, live gaze yaw/pitch response, RECENTER reset, dwell activation of `AUTO PAL`, touch selection of scene 02 → effect 1 with menu closing to a clean stereo view, and canvas tap reopening the VR menu.

## Included from v1.2.0 — audio reactivity and interactive scene menu

- **Live audio-reactive effects — microphone or picked music file**
  - Toolbar **AUDIO** button or `SYNTH / MIC / FILE…` in the scene menu.
  - **MIC:** `AudioRecord` + on-device FFT extracts level, bass, mid, treble and bass-onset beat (optional `RECORD_AUDIO` runtime permission).
  - **FILE:** system file picker (`audio/*`) → `MediaPlayer` loops the track while `Visualizer` supplies waveform/FFT analysis for the same band mapping.
  - Audio bands and beat override synthesised 120 BPM control signals, MOD sources, beat pulse and Alchemy energy buffers; without audio the synth clock takes over.
- **Gaze / touch scene menu with thumbnails and live settings**
  - 17 packaged WebP thumbnails, current scene highlight, audio source (`SYNTH / MIC / FILE…`), palette prev/next, motion toggle, time dilation, motion gain, bloom, exposure, fader, lens distortion, mirror, depth, LUT, auto palette, fade white, `FLAT / VR`, `RECENTER` and `CLOSE`.
  - Flat mode: touch-driven. Stereo VR: lens-warped per-eye rendering with head-tracked gaze + 1.1 s dwell; touch fallback. Tap canvas once in VR to reopen the menu.
- **Optional manifest permission:** `android.permission.RECORD_AUDIO` only. Audio never leaves the device; no INTERNET permission.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.2.2.apk` | Signed, zipaligned APK pinned to this release | 1,511,925 B (1.44 MB) | `b7601182b0149c142e279715adb312ef71696b6f8527ad6943e315f979d5e98f` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,511,925 B (1.44 MB) | `b7601182b0149c142e279715adb312ef71696b6f8527ad6943e315f979d5e98f` |
| `amazing-v1.2.2.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,274,806 B (1.21 MB) | `0cc89edfec28b13dcee332cac0e46d46fc7a53059b887ad3f42c0822347df301` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.2/amazing-v1.2.2.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.2/amazing-v1.2.2.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.2/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.2/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.2.2 (5); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.2.2`, versionCode `5`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so` and all 17 WebP scene thumbnails under `assets/thumbs/`.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080) for v1.2.2: drag changed camera yaw/pitch (`YAW -030° / PIT +08°`); a single canvas tap recentred it to `YAW -000° / PIT -00°` while energy buffers kept updating. Prior v1.2.1 verification: lens-warped per-eye VR menu, live gaze yaw/pitch, RECENTER, dwell activation of `AUTO PAL`, touch scene selection to effect 1 and canvas-tap reopening. Microphone/file audio pickers were compile- and manifest-verified but not exercised with real audio on the headless emulator.
- `SHA256SUMS` entries for `amazing-v1.2.2.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.2.2.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.2/amazing-v1.2.2.apk
adb install -r amazing-v1.2.2.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.2.2.apk, amazing-latest.apk, amazing-v1.2.2.aab, SHA256SUMS
git add releases && git commit -m "release: v1.2.2" && git tag v1.2.2 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
