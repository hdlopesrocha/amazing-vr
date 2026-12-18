#!/usr/bin/env bash
# Build, verify and stage the signed release artifacts into ./releases using the
# public distribution names:
#   amazing-v<version>.apk   versioned APK
#   amazing-latest.apk       latest alias of the same APK
#   amazing-v<version>.aab   versioned App Bundle
#   SHA256SUMS, RELEASE_NOTES.md
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

VERSION="$(sed -n "s/.*versionName '\([^']*\)'.*/\1/p" app/build.gradle | head -1)"
[ -n "$VERSION" ] || { echo "Could not read versionName from app/build.gradle" >&2; exit 1; }
TAG="v${VERSION}"
SDK_DIR="$(sed -n 's/^sdk\.dir=//p' local.properties | head -1)"
[ -d "$SDK_DIR" ] || SDK_DIR="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/android-sdk}}"
BUILD_TOOLS="$(ls -d "$SDK_DIR"/build-tools/* 2>/dev/null | sort -V | tail -1)"
[ -x "$BUILD_TOOLS/apksigner" ] || { echo "apksigner not found under $SDK_DIR/build-tools" >&2; exit 1; }

if [ ! -f keystore.properties ]; then
  echo "keystore.properties is missing: release APK would be unsigned. Aborting." >&2
  exit 1
fi

echo "==> Building signed release APK + AAB (version $VERSION)"
./gradlew --offline assembleRelease bundleRelease

APK_SRC="app/build/outputs/apk/release/app-release.apk"
AAB_SRC="app/build/outputs/bundle/release/app-release.aab"
APK_NAME="amazing-v${VERSION}.apk"
APK_LATEST="amazing-latest.apk"
AAB_NAME="amazing-v${VERSION}.aab"

echo "==> Verifying APK signature and alignment"
"$BUILD_TOOLS/apksigner" verify --verbose --print-certs "$APK_SRC" | sed -n '1,14p'
"$BUILD_TOOLS/zipalign" -c 4 "$APK_SRC"
echo "zipalign: OK"

if "$BUILD_TOOLS/aapt" dump xmltree "$APK_SRC" AndroidManifest.xml | grep -q 'android:debuggable'; then
  echo "Release APK is marked debuggable. Aborting." >&2
  exit 1
fi
echo "debuggable: false (OK)"

mkdir -p releases
# Keep only the current release's versioned artifacts plus the latest alias.
find releases -maxdepth 1 -type f \( -name 'amazing-v*.apk' -o -name 'amazing-v*.aab' \) ! -name "$APK_NAME" ! -name "$AAB_NAME" -delete
cp "$APK_SRC" "releases/$APK_NAME"
cp "$APK_SRC" "releases/$APK_LATEST"
cp "$AAB_SRC" "releases/$AAB_NAME"
(
  cd releases
  sha256sum "$APK_NAME" "$APK_LATEST" "$AAB_NAME" > SHA256SUMS
)
echo "==> Staged release artifacts"
ls -l "releases/$APK_NAME" "releases/$APK_LATEST" "releases/$AAB_NAME" releases/SHA256SUMS
cat releases/SHA256SUMS
