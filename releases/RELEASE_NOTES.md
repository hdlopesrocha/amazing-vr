# Amazing — v1.4.2 Release

**Tag:** `v1.4.2`
**Package:** `com.amazingvr.app`
**Version:** `1.4.2` (versionCode `10`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.4.2

## What's fixed in v1.4.2 — VR eye focus / optical alignment

- **Per-eye optical-centre alignment** — each eye's rendered image is now shifted inward from
  the physical screen half centre to the nominal viewer-lens IPD (62 mm), using the display's
  physical DPI passed from Android. On wide 20:9 phones the half-screen centres sit much farther
  apart than headset lenses; previously that forced the eyes to diverge and the stereo pair would
  not fuse. On narrow displays the same calculation can shift slightly outward.
- **Consistent across the whole VR frame** — the offset is applied to the lens pre-distortion centre,
  edge fade/vignette, mirror fold, world-space 3D menu panel overlay and both touch/gaze menu
  picking, so the scene, menu and reticle stay aligned with the lenses.
- **Physical DPI bridge** — `MainActivity` forwards `DisplayMetrics.xdpi`/`ydpi` to the native
  renderer; the shift is clamped to a safe range and falls back to zero when DPI is unavailable.
- **README / web release metadata** — documented the lens-centre alignment and updated all
  download links to `v1.4.2`.

## Included from v1.4.1 / v1.4.0 / v1.3.x

- **Redesigned Parallax Zome** (v1.4.1) — layered lake landscape, floating Zome islands, rosette
  mandala, ribbons, foreground leaves and 8-card light-field filmstrip.
- **All 17 effects tuned by explicit bass/mid/high bands** (v1.4.0), with dynamic Alchemy
  buffers, balanced audio-driven bloom, and the Visualizer milliHertz sampling-rate fix.
- **VR fixes** (v1.3.1): correct per-eye aspect, camera/stereo projection for all 12 stage scenes.
- **World-space 3D scene menu** (v1.3.0), tap-screen camera recentre, audio inputs and 4 output modes.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.4.2.apk` | Signed, zipaligned APK pinned to this release | 1,584,685 B (1.51 MB) | `2e078db41588c9ad62c373879aaf517c71412c217913c0755f3b4d4356c4a0a2` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,584,685 B (1.51 MB) | `2e078db41588c9ad62c373879aaf517c71412c217913c0755f3b4d4356c4a0a2` |
| `amazing-v1.4.2.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,351,687 B (1.29 MB) | `63b280ba494029e353bb796c4685125151fb144c0b87e2bea9d4b0ee78951980` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/amazing-v1.4.2.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/amazing-v1.4.2.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/build_shaders.sh` rebuilt the SPIR-V shaders; `postFlat.frag.spv` contains the per-eye optical-centre shift and the other shader binaries are unchanged in behaviour.
- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.4.2 (10); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.4.2`, versionCode `10`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080 @ 420 dpi): signed release installed; stereo VR eye images now shift inward by ~87 px to align with the 62 mm viewer lens spacing; stereo scene and 3D menu panel remain fusible and the VR menu gaze/touch transform follows the same offset.
- `SHA256SUMS` entries for `amazing-v1.4.2.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.4.2.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.2/amazing-v1.4.2.apk
adb install -r amazing-v1.4.2.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.4.2.apk, amazing-latest.apk, amazing-v1.4.2.aab, SHA256SUMS
git add releases && git commit -m "release: v1.4.2" && git tag v1.4.2 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
