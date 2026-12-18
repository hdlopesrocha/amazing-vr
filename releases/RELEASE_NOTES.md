# Amazing — v1.2.0 Release

**Tag:** `v1.2.0`
**Package:** `com.amazingvr.app`
**Version:** `1.2.0` (versionCode `3`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.2.0

## What's new in v1.2.0

- **Live audio-reactive effects — microphone or picked music file**
  - Tap **AUDIO** in the bottom toolbar (cycles `SYNTH → MIC → FILE…`) or open **SCENES** and pick `SYNTH / MIC / FILE…` directly.
  - **MIC:** `AudioRecord` captures the microphone and an on-device FFT extracts level, bass, mid, treble and beat onset. Android asks for the optional `RECORD_AUDIO` permission the first time you enable microphone or file analysis.
  - **FILE:** pick any audio file through the system file picker; `MediaPlayer` plays it on a loop while Android `Visualizer` supplies FFT/waveform data for the same band analysis.
  - Audio bands and beat override the synthesised 120 BPM control signals, MOD sources, beat pulse and Alchemy energy buffers, so every effect reacts to the music. With no audio source the built-in synth clock takes over seamlessly.
  - The HUD and scene menu show the active source, level, bass/mid/high and beat meter.
- **VR gaze-driven scene menu**
  - Entering **VR** mode opens a stereo per-eye scene menu showing all 17 scenes as thumbnails plus live settings.
  - Aim with your head: the gaze reticle follows head rotation relative to the menu reference frame; hold gaze on a card or button for ~1.1 s (dwell ring fills) to activate it. Touch selection still works as a fallback.
  - Selecting a scene closes the menu to the clean stereo view. Tap the canvas once in VR to reopen the gaze menu at any time.
  - Gaze-accessible settings: audio source (`SYNTH` / `MIC` / `FILE…`), Color Story previous/next (12 palettes), motion on/off, time dilation, motion gain, bloom, exposure, fader, VR lens distortion, mirror, depth, LUT, auto palette, fade white, plus `FLAT` / `VR` mode toggle and `CLOSE`.
- **Interactive scene browser with thumbnails & settings**
  - New **SCENES** overlay works in both flat mode (touch) and stereo VR (gaze + touch): 17 packaged WebP thumbnails, current-scene highlight, audio source controls and the same live settings as the VR menu.
- **New manifest permission:** `android.permission.RECORD_AUDIO` (optional; requested only when you choose microphone or file FFT). Audio is analysed on-device and never leaves the phone. No INTERNET permission.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.2.0.apk` | Signed, zipaligned APK pinned to this release | 1,511,429 B (1.44 MB) | `08ceade3e0debf38df988c2f52f489b2f76f4caefe3abece68cbc0a347b6f4bd` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,511,429 B (1.44 MB) | `08ceade3e0debf38df988c2f52f489b2f76f4caefe3abece68cbc0a347b6f4bd` |
| `amazing-v1.2.0.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,271,170 B (1.21 MB) | `e5262e03efb6b07440f4173087e07708aefc40029520ecc84bfbee9d443fc0a5` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.0/amazing-v1.2.0.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.0/amazing-v1.2.0.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.0/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.0/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Highlights

- 17 real-time Vulkan effects: Lotus Mandala, Helix Spirals, Flowing Ribbons, Swarm Vortex, Particle Fields, Zome Portals, Alchemy Pulse, plus all ten Creative Frontiers (Chromatic Breath, Turing Bloom, Cymatic Corolla, Lumen Roots, Mycelial Choir, Prism Splat Blossom, Einstein Corolla, Parallax Zome, Dreamweave, Aurora Mycelium).
- Gyro/rotation-vector head tracking and accelerometer/linear-acceleration motion reactivity plus live microphone/music-file audio reactivity (level, bass, mid, treble, beat).
- Output modes: Flat/VJ, stereo phone-HMD VR with per-eye projection, IPD, lens pre-distortion, chromatic aberration and a gaze-driven stereo scene menu; 360° equirectangular and 180° fulldome (six-face cubemap capture + reprojection).
- 17 packaged scene thumbnails, live settings and audio source controls in the interactive scene menu.
- Only the hand-compiled per-effect SPIR-V (`stage5..16`, `postFlat`, `postCube`, etc.) is packaged; no auto-compiled duplicate shader assets.
- Companion Vue 3 showcase & download site (GitHub Pages + `gh-pages` branch).

## Verification performed for this release

- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.2.0 (3); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.2.0`, versionCode `3`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so` and all 17 WebP scene thumbnails under `assets/thumbs/`; legacy-branding scan and dex/native compile passed.
- `SHA256SUMS` entries for `amazing-v1.2.0.apk` and `amazing-latest.apk` match; both files are byte-identical.
- Note: interactive runtime testing on an emulator was not repeated for this build because the shared emulator was in use by another task; build, manifest, permission, asset, signing and checksum checks passed. Please report any device-specific audio/menu tuning (visualizer capture rate, mic gain) if needed.

## Install

```bash
curl -L -o amazing-v1.2.0.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.2.0/amazing-v1.2.0.apk
adb install -r amazing-v1.2.0.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.2.0.apk, amazing-latest.apk, amazing-v1.2.0.aab, SHA256SUMS
git add releases && git commit -m "release: v1.2.0" && git tag v1.2.0 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
