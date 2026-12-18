# Amazing — v1.1.0 Release

**Tag:** `v1.1.0`
**Package:** `com.amazingvr.app`
**Version:** `1.1.0` (versionCode `2`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.1.0

## What changed in v1.1.0

- Rebranded the project to **Amazing** across the Android app, native renderer, web showcase, docs and release assets.
- New Android application ID `com.amazingvr.app`, native library `libamazing.so` and launcher label **Amazing**.
- New release signing key (`keystore/amazing-release.jks`, alias `amazing`, RSA 4096). Because both the application ID and signing key changed, uninstall any earlier build before installing v1.1.0.
- Release assets follow the standard naming convention: `amazing-v1.1.0.apk` (immutable) and `amazing-latest.apk` (byte-identical latest alias).

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.1.0.apk` | Signed, zipaligned APK pinned to this release | 1,288,655 B (1.23 MB) | `3127407535f1ead05e42a362f1b4fd476873c58b2218e5feb4e4cbea446d56e2` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,288,655 B (1.23 MB) | `3127407535f1ead05e42a362f1b4fd476873c58b2218e5feb4e4cbea446d56e2` |
| `amazing-v1.1.0.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,074,443 B (1.02 MB) | `455232039454ce748e5c69456bd01bf24c5450386343f4673066478199e53804` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.1.0/amazing-v1.1.0.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.1.0/amazing-v1.1.0.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.1.0/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.1.0/RELEASE_NOTES.md`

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
- Gyro/rotation-vector head tracking and accelerometer/linear-acceleration motion reactivity with live Heat/Mass/Flow/Light Alchemy bars, BPM clock, LFOs, Time Dilation (0.01–2×), 12 Color Stories and the full post stack (Bloom, Exposure, Depth, LUT, Fader, Mirror).
- Output modes: Flat/VJ, stereo phone-HMD VR with per-eye projection, IPD, lens pre-distortion and chromatic aberration, 360° equirectangular and 180° fulldome (six-face cubemap capture + reprojection).
- Only the hand-compiled per-effect SPIR-V (`stage5..16`, `postFlat`, `postCube`, etc.) is packaged; no auto-compiled duplicate shader assets.
- Companion Vue 3 showcase & download site (GitHub Pages + `gh-pages` branch) with effect explorer, sensor-lab simulation, architecture notes and direct GitHub Release downloads.

## Verification performed for this release

- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.1.0 (2); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.1.0` and versionCode `2`; compressed native libraries are `lib/arm64-v8a/libamazing.so` and `lib/x86_64/libamazing.so`.
- APK asset scan confirms no legacy branding strings remain in the packaged manifest, dex, resources or native libraries.
- `SHA256SUMS` entries for `amazing-v1.1.0.apk` and `amazing-latest.apk` match; both files are byte-identical.
- GitHub Release assets (`amazing-v1.1.0.apk`, `amazing-latest.apk`, `amazing-v1.1.0.aab`, `SHA256SUMS`, `RELEASE_NOTES.md`) are published by `.github/workflows/release.yml` on tag `v1.1.0`; the Vue site is built and pushed to `gh-pages` by `.github/workflows/pages.yml` and served at https://hdlopesrocha.github.io/amazing-vr/.

## Install

```bash
curl -L -o amazing-v1.1.0.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.1.0/amazing-v1.1.0.apk
adb install -r amazing-v1.1.0.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.1.0.apk, amazing-latest.apk, amazing-v1.1.0.aab, SHA256SUMS
git add releases && git commit -m "release: v1.1.0" && git tag v1.1.0 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
