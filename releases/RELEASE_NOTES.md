# Amazing — v1.3.1 Release

**Tag:** `v1.3.1`
**Package:** `com.amazingvr.app`
**Version:** `1.3.1` (versionCode `7`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.3.1

## What's fixed in v1.3.1 — every scene works in VR, with working camera everywhere

- **Correct per-eye VR aspect ratio.** Stereo render targets were allocating a full swapchain-width
  buffer *per eye* (`eyeW / sceneH ≈ 2.22` instead of the 1.11 aspect of a side-by-side eye half),
  which anamorphically stretched/cropped every scene, the lens warp and the 3D menu panel. Each eye
  now renders at half swapchain width (`eyeW = extent.width × 0.5 × scale`), so projection, IPD,
  barrel pre-distortion (`vrWarp`), menu ray-casting and touch picking all share the same true
  per-eye aspect. VR also renders fewer pixels per eye at the same quality tier.
- **Camera/head-look now works in all 17 scenes.** The 12 procedural stage scenes (effects 5–16)
  previously sampled only screen UVs and completely ignored the camera, so turning your head in VR
  (or dragging the view in flat mode) did nothing. They now ray-cast a per-eye view ray from the
  camera (`camPos`, `camRight`, `camUp`, `camFwd`) onto a world-space stage plane at `z = -2.65`
  (matching the stage geometry/tree depth), so:
  - gyro head tracking, drag-look, tap-to-recentre and sensor rotation transform every scene;
  - left and right eyes see genuine stereo parallax on the stage plane as well as on 3D geometry;
  - mixed scenes (Alchemy Pulse, Turing Bloom, Lumen Roots, Prism Splat Blossom, Aurora Mycelium)
    keep the flat 64° world scale so their stage artwork stays aligned with meshes, tree lines and
    splats; pure stage scenes adapt their layout to the current eye aspect;
  - simulated RD/Physarum fields use repeat sampling so texture-driven stage scenes stay continuous
    while looking around.
- **Fixed world-space 3D menu proportions.** With the corrected eye aspect the scene menu panel is
  now properly wide/crisp in each eye with matching lens-distorted edges; gaze/dwell and touch
  selection were re-verified across all 17 cards.
- **Verified in VR on the emulator:** all 17 scenes render in stereo; measured left/right eye
  parallax is present (≈13–14 px shift on stage scenes); emulator rotation-vector rotation moves
  stage scenes (Zome Portals, Mycelial Choir, Cymatic Corolla tested) as well as geometry scenes;
  flat drag-look rotates Zome Portals (`YAW +022°`); gaze dwell still activates a card and closes
  the menu. Microphone/file audio pickers remain compile- and manifest-verified only.

## Included from v1.3.0

- **World-space 3D scene menu**: painted 800×720 UI bitmap uploaded to a Vulkan texture, composited
  as a ray-cast quad fixed in the scene (not head-locked) with stereo parallax and lens warp; native
  gaze hit/dwell, inverse-warped touch picking, `RECENTER`, `FLAT/VR`, `CLOSE`, auto re-centring.
- **Previously available:** live microphone / picked-file audio FFT reactivity, 17 effects, 4 output
  modes (flat/VJ, stereo VR, 360° equirectangular, 180° fulldome), tap-screen camera recentre.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.3.1.apk` | Signed, zipaligned APK pinned to this release | 1,527,221 B (1.46 MB) | `ba745d7ceaf5a2218ac9e06c82ae355704e9fc32de6971d6be7a624f2fb06029` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,527,221 B (1.46 MB) | `ba745d7ceaf5a2218ac9e06c82ae355704e9fc32de6971d6be7a624f2fb06029` |
| `amazing-v1.3.1.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,295,985 B (1.24 MB) | `b752eb9f31c150bd252216e4877ec3c152124d44824c06961ff40309626151f1` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.1/amazing-v1.3.1.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.1/amazing-v1.3.1.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.1/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.1/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/build_shaders.sh` regenerated all 28 SPIR-V binaries after the stage shader change.
- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.3.1 (7); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.3.1`, versionCode `7`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so`, 28 compiled SPIR-V shaders and 17 WebP scene thumbnails under `assets/thumbs/`; no legacy branding strings.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080): VR render target now logs `eye 483x435, stereo scene 966x435` (aspect 1.111) instead of 2.22; all 17 scenes selected in VR via the 3D menu and captured; measured left/right eye shift ≈13–14 px on stage scenes; emulator rotation-vector tilt shifted Zome Portals, Mycelial Choir and Cymatic Corolla with the camera; flat drag changed HUD to `YAW +022°` and rotated Zome Portals; gaze dwell selected card 17 (`AURORA MYCELIUM`, effect 16) and closed the menu.
- `SHA256SUMS` entries for `amazing-v1.3.1.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.3.1.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.3.1/amazing-v1.3.1.apk
adb install -r amazing-v1.3.1.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.3.1.apk, amazing-latest.apk, amazing-v1.3.1.aab, SHA256SUMS
git add releases && git commit -m "release: v1.3.1" && git tag v1.3.1 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
