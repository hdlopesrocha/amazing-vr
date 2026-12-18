# Microdose Vulkan Lab — v1.0.0 Release

**Tag:** `v1.0.0`  
**Package:** `com.amazingvr.microdose`  
**Version:** `1.0.0` (versionCode `1`)  
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)  
**Native ABIs:** `arm64-v8a`, `x86_64`  
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)  
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/  
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.0.0

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.0.0.apk` | Signed, zipaligned APK pinned to this release | 1,288,943 B (1.23 MB) | `26c807b5e21ea79b2a9023926d88c9868a2553955a7998d23dc7d53a3a84c860` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,288,943 B (1.23 MB) | `26c807b5e21ea79b2a9023926d88c9868a2553955a7998d23dc7d53a3a84c860` |
| `amazing-v1.0.0.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,074,395 B (1.02 MB) | `82abd5733dec33a9d929228675958491c793490b7d60519143404e731927e945` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.0.0/amazing-v1.0.0.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.0.0/amazing-v1.0.0.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.0.0/SHA256SUMS`

For future releases, `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` keeps resolving to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/microdose-release.jks`, alias `microdose`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Microdose Vulkan Lab, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `5f352457ac2a8d127fb90d10104f646852144dbaef585424348de17c10390d13`
- **Public key SHA-256:** `5f3468f3fda3beace5073fb2d9cd8c286e58d3a5b1031e5202544c6748975002`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Highlights

- 17 real-time Vulkan effects: Lotus Mandala, Helix Spirals, Flowing Ribbons, Swarm Vortex, Particle Fields, Zome Portals, Alchemy Pulse, plus all ten Creative Frontiers (Chromatic Breath, Turing Bloom, Cymatic Corolla, Lumen Roots, Mycelial Choir, Prism Splat Blossom, Einstein Corolla, Parallax Zome, Dreamweave, Aurora Mycelium).
- Gyro/rotation-vector head tracking and accelerometer/linear-acceleration motion reactivity with live Heat/Mass/Flow/Light Alchemy bars, BPM clock, LFOs, Time Dilation (0.01–2×), 12 Color Stories and the full post stack (Bloom, Exposure, Depth, LUT, Fader, Mirror).
- Output modes: Flat/VJ, stereo phone-HMD VR with per-eye projection, IPD, lens pre-distortion and chromatic aberration, 360° equirectangular and 180° fulldome (six-face cubemap capture + reprojection).
- Only the hand-compiled per-effect SPIR-V (`stage5..16`, `postFlat`, `postCube`, etc.) is packaged; no auto-compiled duplicate shader assets.
- Companion Vue 3 showcase & download site (GitHub Pages + `gh-pages` branch) with effect explorer, sensor-lab simulation, architecture notes and direct GitHub Release downloads.

## Verification performed for this release

- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.0.0 (1); SDK 28/35.
- APK contains exactly the 28 expected shader binaries from `app/src/main/assets/shaders` with matching hashes (no stale `post.frag.spv` / `stage.frag.spv`).
- Runtime: installed the signed release APK on an Android 15 x86_64 emulator (SwiftShader Vulkan 1.3, 2400×1080); launched `com.amazingvr.microdose/.MainActivity`; all 17 effects cycled with matching `effect -> N` logs and no crash; VR stereo mode rebuilt the stereo target and rendered (`mode=1`); package verified non-debuggable (`run-as` rejected).
- GitHub Release assets (`amazing-v1.0.0.apk`, `amazing-latest.apk`, `amazing-v1.0.0.aab`, `SHA256SUMS`, `RELEASE_NOTES.md`) are published by `.github/workflows/release.yml` on tag `v1.0.0`; the Vue site is built and pushed to `gh-pages` by `.github/workflows/pages.yml` and served by GitHub Pages at https://hdlopesrocha.github.io/amazing-vr/.
- Note: low FPS observed on the emulator is SwiftShader CPU rasterisation at 2400×1080; physical Vulkan GPUs use native rasterisation and higher internal resolution tiers.

## Install

```bash
curl -L -o amazing-v1.0.0.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.0.0/amazing-v1.0.0.apk
adb install -r amazing-v1.0.0.apk
adb shell am start -n com.amazingvr.microdose/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.0.0.apk, amazing-latest.apk, amazing-v1.0.0.aab, SHA256SUMS
git add releases && git commit -m "release: v1.0.0" && git tag v1.0.0 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
