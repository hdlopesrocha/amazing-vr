# Microdose Vulkan Lab — Vue showcase & download site

A self-contained **Vue 3 + Vite** landing site that describes the native Android Vulkan app and links every download to its signed assets on **GitHub Releases**. It is a static build with no backend, published to GitHub Pages from the `gh-pages` branch.

- **Live:** https://hdlopesrocha.github.io/amazing-vr/
- **Repository:** https://github.com/hdlopesrocha/amazing-vr
- **Release assets:** `amazing-v1.0.0.apk` (pinned), `amazing-latest.apk` (latest alias), `amazing-v1.0.0.aab`, `SHA256SUMS`.

![Desktop hero](../docs/web/hero.webp)

> Preview captures live in `../docs/web/` (`hero.webp`, `effects.webp`, `effect-modal.webp`, `sensors.webp`, `outputs.webp`, `download.webp`, `mobile-hero.webp`, `mobile-sensors.webp`).

## What's on the site

- **Hero** — animated auto-advancing showcase carousel of six effects, live release metadata, APK size, SHA-256 copy button, primary download CTA and a six-metric strip.
- **Effect library** — all 17 effects with HD screenshots, filter tabs (**All 17 / Core 7 / Creative Frontiers 10**), and an accessible detail modal (report basis, how it renders, systems, prev/next, keyboard `←` `→` `Esc`).
- **Gyroscope & motion** — explains the four sensor streams and the native V · Reversal · Smoothness → Heat/Mass/Flow/Light mapping. Includes copyable ADB sensor commands and a **simulated telemetry instrument** (spin-up → reversal/shake → settle) that runs the same leaky energy model as the app in your browser.
- **Outputs & post** — Flat/VJ, stereo VR, 360° equirectangular and fulldome cards plus the six-module post-process chain.
- **Architecture** — five-stage frame graph, implementation stats (lines of C++/GLSL, 28 SPIR-V binaries, 0 permissions, adaptive resolution) and four “Field notes” scope cards.
- **Download** — signed APK and AAB buttons, full SHA-256 checksum with copy button, signer fingerprint, requirements chips, three-step install guide, verification list and controls-drawer preview.
- **Responsive glass UI** — sticky header with scroll-spy, mobile drawer, self-hosted Space Grotesk & JetBrains Mono, dark cosmic theme, `prefers-reduced-motion` support.

## Quick start

Requires Node **20.19+ / 22.12+** (built with Node 22.22 and npm 10.9).

```bash
cd web
npm install          # only needed once (node_modules is git-ignored)
npm run dev          # syncs assets, starts Vite at http://localhost:5173
npm run build        # syncs assets, emits static production site in web/dist
npm run preview      # serves web/dist at http://localhost:4173
```

A preview server was left running while building this project at `http://localhost:4173/` (`web/dist`).

## Asset pipeline

`npm run dev` / `npm run build` run `scripts/sync-assets.mjs` first. It copies optimised images into `web/public/media/` and generates `web/public/downloads/release.json` with the GitHub Release URLs. The APK/AAB are **not** bundled into the site.

| Source | Destination | Notes |
|---|---|---|
| `docs/screenshots/web/screens/*.webp` | `public/media/screens/` | 17 effects, 1920×864, ~20–95 KB each |
| `docs/screenshots/web/outputs/*.webp` | `public/media/outputs/` | VR stereo, 360°, fulldome, controls drawer |
| `releases/amazing-v<version>.apk`, `releases/amazing-latest.apk` | verified, linked via `release.json` | GitHub Release assets (`releases/download/v1.0.0/amazing-v1.0.0.apk`, `releases/latest/download/amazing-latest.apk`) |
| `releases/amazing-v<version>.aab` | verified, linked via `release.json` | signed App Bundle on the GitHub Release |
| `releases/SHA256SUMS`, `releases/RELEASE_NOTES.md` | verified, linked via `release.json` | attached to the GitHub Release |
| generated `public/downloads/release.json` | `public/downloads/` | version, sizes, SHA-256, signer cert, GitHub URLs — fetched at runtime |

Sizes and hashes are computed from the actual files in `releases/`; the sync step aborts if `SHA256SUMS` disagrees, or if `amazing-latest.apk` is not byte-identical to the versioned APK. The committed fallback in `src/App.vue` mirrors the current release and is overridden by `release.json` when served.

### Updating screenshots or a release

1. Capture new 2400×1080 clean frames into `docs/screenshots/hd/` using the file names `NN_slug.png` (the 17 names are listed in `src/data/effects.js`).
2. Rebuild the web-optimised derivatives:
   ```bash
   python3 ../scripts/optimize_web_images.py   # uses Pillow + WebP; writes docs/screenshots/web/
   ```
3. Publish the Android release so `releases/` contains the new APK/AAB + checksums:
   ```bash
   ./scripts/publish_release.sh
   ```
4. Rebuild the site:
   ```bash
   npm run build
   ```
   If the version name changes, also update `fallbackRelease` in `src/App.vue` (runtime metadata still comes from `release.json`).

## Deployment

`web/dist/` is a pure static bundle (~4.1 MB including both Android artifacts) built with `base: './'`, so it works at a domain root, a sub-path, or any static host (Netlify, GitHub Pages, S3, nginx, `python3 -m http.server`, etc.). No server-side routing is required. The `.apk` and `.aab` are served as static files from `downloads/`; configure your host's MIME types if needed (`application/vnd.android.package-archive` for `.apk`).

### Automatic deployment (GitHub Actions)

`.github/workflows/pages.yml` runs on pushes to `master` that touch `web/**`, `docs/screenshots/web/**`, `releases/**`, `app/build.gradle` or the workflow itself:

1. `npm ci && npm run build` inside `web/`
2. pushes `web/dist` to the `gh-pages` branch via `peaceiris/actions-gh-pages@v4`
3. configures and deploys GitHub Pages via `actions/configure-pages@v5`, `actions/upload-pages-artifact@v3` and `actions/deploy-pages@v4`

The sibling `.github/workflows/release.yml` runs on tag pushes `v*` and creates/updates the GitHub Release with `amazing-v<version>.apk`, `amazing-latest.apk`, `amazing-v<version>.aab` and `SHA256SUMS`.

## Project structure

```
web/
  package.json              scripts: sync, dev, build, preview
  vite.config.js            Vue plugin, base './', port 5173 / preview 4173
  index.html                meta, title, favicon, app mount
  public/
    favicon.svg
    media/                  generated by sync (webp screenshots)
    downloads/              generated by sync (APK, AAB, checksums, release.json)
  scripts/
    sync-assets.mjs         pulls docs/screenshots/web + releases + release.json
  src/
    main.js                 fonts, global CSS, v-reveal directive
    App.vue                 loads release.json, composes sections
    styles/main.css         tokens, ambient background, buttons, reveal, base
    data/effects.js         17 effects, hero slides, 4 outputs, 6 post modules, 12 palettes
    directives/reveal.js    IntersectionObserver reveal
    utils/asset.js          base-aware public asset URLs
    utils/clipboard.js      clipboard with textarea fallback
    components/
      SiteHeader.vue        sticky glass nav, scroll-spy, mobile drawer
      HeroShowcase.vue      carousel viewer, floating chips, CTA, stats strip
      EffectExplorer.vue    filters, cards, keyboard handling, modal state
      EffectModal.vue       teleported dialog with report basis & mechanisms
      SensorLab.vue         sensor explanations, ADB snippet, live telemetry preview
      OutputModes.vue       four outputs + post chain
      ArchitectureSection.vue frame graph, specs, field notes
      DownloadSection.vue   APK/AAB CTAs, checksum copy, install steps, proof
      SiteFooter.vue        brand, links, build facts, disclaimer
      LotusMark.vue         inline SVG logo
  dist/                     static production build (git-ignored; regenerate with npm run build)
```

## Verification performed

- `npm run build` → Vite production build succeeded (JS 155 KB / 58 KB gzip, CSS 66 KB / 15 KB gzip, total `dist/` 4.1 MB including release binaries).
- Headless Chrome at 1440×1000 and 390×844 (with motion enabled and `prefers-reduced-motion`):
  - Hero carousel next arrow advances Aurora Mycelium → Einstein Corolla; auto-advance and progress bars work.
  - Effect filters: 17 cards → 10 Creative Frontiers; modal opens, locks scroll, arrow-key advances to Cymatic Corolla, `Esc` closes and unlocks scroll.
  - Sensor simulator: idle HUD → button triggers `REVERSAL · SHAKE`, gyro 2.38 rad/s, accel 12.9 m/s², Mass jumps 0.05 → 0.76, status returns to `IDLE`; waveform and bars animate.
  - Download links return HTTP 200 and carry `download` attributes; displayed SHA-256 matches `SHA256SUMS` / `release.json`.
  - Mobile: menu opens as an opaque drawer, links navigate and unlock scroll, no horizontal page overflow; only intentional clipped children inside horizontal scroll rows and the blurred decorative aura exceed the viewport.
  - No console errors, no failed requests, all 17 WebP screenshots + 4 output captures + fonts loaded.
