# AGENTS.md — amazing-vr (Amazing)

Amazing — native Android Vulkan 1.1 instrument (C++20 + Java platform layer + GLSL 450 shaders) with a Vue 3 showcase and download site in `web/`.

## Android APK release standard (mandatory)

All hdlopesrocha projects with Android APKs share one GitHub Releases asset naming convention:

| Asset | Pattern | Purpose |
| --- | --- | --- |
| Versioned APK | `<App>-v<X.Y.Z>.apk` | Immutable APK for release tag `vX.Y.Z` |
| Latest alias | `<App>-latest.apk` | Byte-identical copy of the versioned APK, refreshed on every stable release |

Rules:

- Every stable GitHub Release MUST attach both the versioned APK and the latest alias (plus `SHA256SUMS` / notes where the repo publishes them).
- Public download links MUST target the latest alias via `https://github.com/hdlopesrocha/<repo>/releases/latest/download/<App>-latest.apk` so they always resolve to the newest stable release.
- Never publish debug or unsigned APKs; never move, delete or reuse a published tag — bump the version instead.
- Keep the user-facing website, release workflow, release notes and portfolio links aligned with these asset names.
- For this repository `<App>` is `amazing` (lowercase): `amazing-vX.Y.Z.apk` and `amazing-latest.apk`, for example:
  - `amazing-v1.3.0.apk`
  - `amazing-latest.apk`
  - `amazing-v1.3.0.aab`
  - latest URL: `https://github.com/hdlopesrocha/amazing-vr/releases/latest/download/amazing-latest.apk`

## Release procedure

```bash
./scripts/publish_release.sh   # builds signed release APK/AAB, verifies and stages releases/
git add releases AGENTS.md && git commit -m "release: vX.Y.Z"
git tag vX.Y.Z && git push origin master --tags
```

`scripts/publish_release.sh` stages `releases/amazing-vX.Y.Z.apk`, `releases/amazing-latest.apk`, `releases/amazing-vX.Y.Z.aab`, `releases/SHA256SUMS` and updates notes. `.github/workflows/release.yml` verifies those staged assets and publishes them to the GitHub Release; `web/scripts/sync-assets.mjs` validates the hashes and generates `web/public/downloads/release.json` for the showcase site (`web/`, deployed to `gh-pages` by `.github/workflows/pages.yml`).

## Verification

- `./gradlew --offline assembleRelease bundleRelease`
- `apksigner verify --verbose --print-certs <apk>` and `zipalign -c 4 <apk>`
- Confirm `releases/amazing-latest.apk` is byte-identical to `releases/amazing-vX.Y.Z.apk` and `SHA256SUMS` matches.
- `cd web && npm run build`
