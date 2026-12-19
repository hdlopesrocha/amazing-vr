# Amazing — v1.4.1 Release

**Tag:** `v1.4.1`
**Package:** `com.amazingvr.app`
**Version:** `1.4.1` (versionCode `9`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.4.1

## What's fixed in v1.4.1 — redesigned Parallax Zome

Effect 14 (G.8 **Parallax Zome**) was rebuilt into a clearer, stylised light-field
lake landscape instead of the previous muddy blobs and cropped filmstrip:

- **Far layer** — deep-to-warm twilight sky gradient, star field, layered drifting cloud
  bands, segmented sun mandala with halo/petals/beads, wavy distant mountain silhouettes,
  soft misted shoreline, a calm lake with sun reflection, broken golden ripple streaks and
  subtle depth fade.
- **Mid layer** — two faceted floating Zome island plateaus with layered strata and glowing
  rims, a crisp 8/12-fold gold-rimmed rosette mandala with radial zome spokes and core glow,
  two satin colour-shifting ribbons weaving across the scene, and floating orbs.
- **Near layer** — two compact stylised foreground leaves framing the lower corners with
  central veins, side veins, rim/specular highlights and aperture-driven edge defocus, plus
  four soft bokeh orbs.
- **Refocus / parallax** — far/mid/near disparity (0.12 / 0.52 / 1.0) driven by pointer drag,
  motion and audio bands; refocus aperture now softens foreground edges without double-image
  ghosting.
- **Filmstrip** — 8 properly rounded light-field cards with correct cell aspect, clean gaps,
  full-scene composition per view, distinct parallax view offsets, dimmed inactive cards and a
  bright gold/cyan active frame + halo that follows the pointer.
- **Framing in VR and flat** — sun, islands, rosette, ribbons, corner leaves and filmstrip are
  composed to stay visible inside the corrected 1.11 per-eye VR framing as well as widescreen
  flat/VJ mode.
- **Music reactivity preserved** — bass expands islands/rosette and boosts lake shimmer/ripples,
  mid drives cloud/layer drift, rosette/ribbon rotation and palette shifts, high sharpens sun
  petals/rosette spokes, stars, ripple streaks and bokeh.

## Included from v1.4.0 / v1.3.x

- **All 17 effects tuned by explicit bass/mid/high bands** (v1.4.0), with dynamic Alchemy
  buffers, balanced audio-driven bloom, and the Visualizer milliHertz sampling-rate fix.
- **VR fixes** (v1.3.1): correct per-eye aspect, camera/stereo projection for all 12 stage scenes.
- **World-space 3D scene menu** (v1.3.0), tap-screen camera recentre, audio inputs and 4 output modes.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.4.1.apk` | Signed, zipaligned APK pinned to this release | 1,583,745 B (1.51 MB) | `e96b2095531cd8d0a9689fc257003d24ed00fa3a70d8700f0e13895566287b15` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,583,745 B (1.51 MB) | `e96b2095531cd8d0a9689fc257003d24ed00fa3a70d8700f0e13895566287b15` |
| `amazing-v1.4.1.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,349,899 B (1.29 MB) | `4cc34e089778894ad85aad31c8952361b64bbad9d8faa67a9c6a7c9bbee3b51a` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.1/amazing-v1.4.1.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.1/amazing-v1.4.1.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.1/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.1/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/build_shaders.sh` rebuilt all 28 SPIR-V binaries with the new Parallax Zome shader.
- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.4.1 (9); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.4.1`, versionCode `9`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080): signed release installed; effect 14 selected and verified in flat mode (clean capture with UI hidden) and stereo VR (lens-warped per-eye view); filmstrip shows 8 rounded cards with the active frame following the pointer; layered parallax (islands/rosette/leaves/filmstrip views) rendered without shader errors.
- Updated `docs/screenshots/14_parallax_zome_clean.png`, `docs/screenshots/hd/15_parallax_zome.png` and `docs/screenshots/web/screens/15_parallax_zome.webp` with the new capture.
- `SHA256SUMS` entries for `amazing-v1.4.1.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.4.1.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.1/amazing-v1.4.1.apk
adb install -r amazing-v1.4.1.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.4.1.apk, amazing-latest.apk, amazing-v1.4.1.aab, SHA256SUMS
git add releases && git commit -m "release: v1.4.1" && git tag v1.4.1 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
