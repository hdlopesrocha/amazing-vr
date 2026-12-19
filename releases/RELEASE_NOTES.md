# Amazing — v1.4.0 Release

**Tag:** `v1.4.0`
**Package:** `com.amazingvr.app`
**Version:** `1.4.0` (versionCode `8`)
**Min SDK:** 28 (Android 9) · **Target/Compile SDK:** 35 (Android 15)
**Native ABIs:** `arm64-v8a`, `x86_64`
**Renderer:** native C++20 + Vulkan 1.1 (no engine, no OpenXR runtime)
**Build type:** Release, `debuggable=false`, non-minified, native `Release` CMake build, HDR16F + D32, signed and zipaligned.

**Download from the web showcase:** https://hdlopesrocha.github.io/amazing-vr/
**Release page:** https://github.com/hdlopesrocha/amazing-vr/releases/tag/v1.4.0

## What's new in v1.4.0 — every effect tuned by bass, mid and high frequencies

- **Explicit per-band audio controls for all 17 effects.** Two new vectors are carried in the shared
  Vulkan UBO (`u.audio` = curved bass / mid / high / level, `u.audio2` = audio beat + live flag;
  UBO now 544 bytes). Every effect function — the 12 procedural stage scenes plus sky, mesh,
  ribbons, sprites, Gaussian splats and glow lines — now uses those bands to tune its own
  parameters instead of only moving global control signals:
  - **Lotus Mandala** — bass opens the petal rings and spin rate, mid tilts/twists petals and shifts
    palette hues, high enlarges/glows the crystal heart and sky sparkles.
  - **Helix Spirals** — bass widens the double helix and geometry ribbons, mid speeds the spiral and
    modulates ribbon waves, high stretches the helix along Z and grows petals/crystals/sprites.
  - **Flowing Ribbons** — bass widens ribbons and scrolls the RGB=XYZ pattern and geometry orbits,
    mid drives ribbon wave amplitude and colour weave, high speeds the weave/threshold and sparkle
    accents.
  - **Swarm Vortex** — bass expands the twin vortices, mid accelerates swirl/bridge streams, high
    spreads depth and scales/glows the sprites.
  - **Particle Fields** — bass drives drift amplitude and field scale, mid sways particles and
    shifts colour/breathing, high expands sparkle/petal sizes and twinkle brightness.
  - **Zome Portals** — bass scales portal hexagons/halos and backdrop breathing, mid rotates/speeds
    the inner portal worlds and shifts colours, high brightens gilded frames, corner sigils,
    highlights and star density.
  - **Alchemy Pulse** — bass widens elemental arms, ring radii and rosette breathing, mid rotates
    arms/swirl and colours, high scales/brightens orbs, sparks and crystal ring glints.
  - **Chromatic Breath** — bass widens/zooms dye bands, mid boosts curl/swirl speed and hue flow,
    high brightens nozzle flare, fine filaments and sparkle density.
  - **Turing Bloom** — bass zooms the RD aura and drives RD growth (feed up / kill down), mid rotates
    the lobes and shifts palette/hue, high sharpens ridges, gloss, emboss and petal glow/sparkle.
  - **Cymatic Corolla** — bass expands the plate and weights mode 1, mid weights mode 2 and speeds
    vibration, high weights mode 3 and drives grain density, ticks and shimmer.
  - **Lumen Roots** — bass pulses horizon energy and tree growth/width/root glow, mid drives mist,
    light-shaft sway and branch sway, high lifts attractors, blossoms, branch shimmer and mist detail.
  - **Mycelial Choir** — bass thickens/brightens veins and voice halos, mid speeds nutrient pulses
    and shifts the colour ramp/web, high boosts travelling pulses, spores and voice cores.
  - **Prism Splat Blossom** — bass breathes the rosette, ring radii and opacity, mid rotates/tilts
    the rosette and shifts hues/backdrop, high sharpens splat kernels, cores, sparkles and stars.
  - **Einstein Corolla** — bass grows the Einstein radius/photon ring, mid speeds accretion rotation
    and lensed-sky zoom, high drives chromatic dispersion, ring thinness and star dust.
  - **Parallax Zome** — bass increases parallax shear, aperture and zoom, mid drives focus breathing
    and layer/bokeh sway, high sharpens layers, active frame glow and star density.
  - **Dreamweave** — bass widens swirl warp and iris scale, mid pushes the clean→dream style blend
    and palette flow, high boosts ornamental strokes, star flecks and edge glow.
  - **Aurora Mycelium** — bass drives the cymatic modes, aura expansion, ground energy and tree
    growth, mid modulates Chromatic Breath/mycelial pulses/tree sway, high lifts stage lines, vein
    sparkle, bokeh and petal/crystal glow.
- **Picked-file FFT frequency fix.** Android `Visualizer` reports sampling rate in **milliHertz**;
  the file analyser was treating it as Hz, putting all FFT bins far above the 28 Hz–9 kHz band
  windows so FILE mode produced silent/weak bands. It now normalises the callback rate (milliHz or
  Hz), handles the documented FFT layout, and sets `SCALING_MODE_NORMALIZED`.
- **Musical energy without white-out.** Audio drive now uses a smooth response curve
  (`pow(v, 0.65) × 1.15`), keeps Alchemy buffers dynamic instead of pinning them at 1.0 on loud
  passages, and tames audio-driven bloom (Control Signal A) plus per-layer brightness so effects
  react strongly while keeping colour/detail at loud volumes.
- **All 17 scenes still render correctly in flat and stereo VR**, with the v1.3.1 per-eye aspect and
  stage-plane camera projection unchanged.

## Included from v1.3.1 / v1.3.0

- **v1.3.1:** correct per-eye VR aspect ratio, camera/stereo ray-cast projection for all 12 stage
  scenes, menu proportions and touch/gaze alignment.
- **v1.3.0:** world-space 3D scene menu panel (Vulkan texture ray-cast in the scene with stereo
  parallax/lens warp, gaze dwell, inverse touch picking, `RECENTER`, `FLAT/VR`, `CLOSE`).
- **v1.2.x:** microphone/file audio inputs, 17 scene thumbnails + live settings, tap-screen camera
  recentre, 360° equirectangular and 180° fulldome output.

## Assets

| File | Purpose | Size | SHA-256 |
|---|---|---|---|
| `amazing-v1.4.0.apk` | Signed, zipaligned APK pinned to this release | 1,568,265 B (1.50 MB) | `19fa0efcdc065eb2c01da24250e724f0c2b8e0b6ebbeba4e8938a8b3c7f3e65a` |
| `amazing-latest.apk` | Byte-identical “latest” alias of the APK | 1,568,265 B (1.50 MB) | `19fa0efcdc065eb2c01da24250e724f0c2b8e0b6ebbeba4e8938a8b3c7f3e65a` |
| `amazing-v1.4.0.aab` | Signed Android App Bundle for Play Console upload (optional) | 1,334,413 B (1.27 MB) | `fc8d9ada83d3f1c189bba99f4a85ee9a6be35619b7022d7fca3245717e80a924` |
| `SHA256SUMS` | Machine-readable checksums | — | — |
| `RELEASE_NOTES.md` | This file | — | — |

### Direct download URLs

- Versioned APK: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.0/amazing-v1.4.0.apk`
- Latest alias: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`
- App Bundle: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.0/amazing-v1.4.0.aab`
- Checksums: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.0/SHA256SUMS`
- Release notes: `https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.0/RELEASE_NOTES.md`

`https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk` always resolves to the newest published `amazing-latest.apk` asset.

## Signing

- **Key:** RSA 4096, PKCS#12 keystore `keystore/amazing-release.jks`, alias `amazing`, validity 10,000 days. The keystore and `keystore.properties` are git-ignored and kept private — **back them up**; future APKs installed over this release must use the same key.
- **APK signature scheme:** v2 verified by `apksigner`; 4-byte zipalign verified.
- **APK signer certificate DN:** `CN=Amazing VR, OU=Release, O=Amazing, L=Local, ST=Local, C=US`
- **APK signer certificate SHA-256:** `28b11141fd6c074290500d8e635adf783296cd8cc0c38924ffab9eeec5d859f9`
- **APK signer certificate SHA-1:** `2fbb4ea9ba75bd69c5dd88635a6d992d4c805080`
- For Google Play, enrol this key as the upload key (Play App Signing) before the first upload.

## Verification performed for this release

- `./scripts/build_shaders.sh` rebuilt all 28 SPIR-V binaries with the expanded 544-byte UBO and band helpers.
- `./scripts/publish_release.sh` → `assembleRelease` + `bundleRelease` succeeded; `apksigner verify --verbose --print-certs` → Verifies (v2); `zipalign -c 4` → OK; manifest not debuggable; version 1.4.0 (8); SDK 28/35.
- `aapt dump badging` confirms package `com.amazingvr.app`, label `Amazing`, versionName `1.4.0`, versionCode `8`, native ABIs `arm64-v8a` + `x86_64`; `aapt dump permissions` lists only optional `android.permission.RECORD_AUDIO`.
- APK contents verified: `lib/arm64-v8a/libamazing.so`, `lib/x86_64/libamazing.so`, 28 compiled SPIR-V shaders and 17 WebP scene thumbnails under `assets/thumbs/`; no debug/property hooks or legacy branding strings.
- Emulator runtime verification (Android 15 x86_64, SwiftShader Vulkan 1.3, 2400×1080):
  - Injected band tests at a frozen `simT` across all 17 effects confirmed independent visual response to bass-only, mid-only and high-only profiles (mean absolute frame delta ranges ≈10–48 / 256 per band, with every effect reacting to all three bands).
  - Full-audio and moderate-audio captures verified across all 17 scenes; loudness/no-white-out balancing retested after tuning, including Lotus, Helix, Prism Splat, Dreamweave and Aurora Mycelium.
  - Final signed release APK installed and launched; VR mode opened the world-space menu with `eye 443x399, stereo scene 886x399` and rendered effect 6 (Alchemy Pulse) cleanly in stereo.
  - Microphone/file audio pickers were compile/manifest-verified; the file FFT sampling-rate bug was fixed and compiled, and audio-path reactivity was verified end-to-end through the renderer's band inputs. Real microphone/music playback was not audible on the headless emulator.
- `SHA256SUMS` entries for `amazing-v1.4.0.apk` and `amazing-latest.apk` match; both files are byte-identical.

## Install

```bash
curl -L -o amazing-v1.4.0.apk \
  https://github.com/hdlopesrocha/amazing-vr/releases/download/v1.4.0/amazing-v1.4.0.apk
adb install -r amazing-v1.4.0.apk
adb shell am start -n com.amazingvr.app/.MainActivity
```

Or open the showcase at https://hdlopesrocha.github.io/amazing-vr/ and tap **Download APK**.

## Re-create this release

```bash
./scripts/build_shaders.sh        # only if GLSL in shaders/ changed
./scripts/publish_release.sh      # builds, verifies signature/zipalign/debuggable, stages amazing-v1.4.0.apk, amazing-latest.apk, amazing-v1.4.0.aab, SHA256SUMS
git add releases && git commit -m "release: v1.4.0" && git tag v1.4.0 && git push origin master --tags
```

Pushing the tag triggers the **Release APK** workflow, which creates/updates the GitHub Release and uploads the assets. Pushing the source (or running the **Deploy Vue showcase** workflow) updates the `gh-pages` branch and GitHub Pages.
