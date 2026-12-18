#!/usr/bin/env bash
# Compiles the GLSL sources in /shaders into SPIR-V stored in app/src/main/assets/shaders.
# GLSL lives outside app/src/main/shaders on purpose: AGP auto-compiles files in that
# source folder and would overwrite our per-effect/hand-compiled SPIR-V variants.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/shaders"
OUT="$ROOT/app/src/main/assets/shaders"
GLSLC="${GLSLC:-glslc}"
mkdir -p "$OUT"

compile() {
  local src="$1" out="$2"
  "$GLSLC" --target-env=vulkan1.1 -O -I "$SRC" "$SRC/$src" -o "$OUT/$out"
  echo "  $src -> $out"
}

compile fullscreen.vert fullscreen.vert.spv
compile sky.frag sky.frag.spv
for e in 5 6 7 8 9 10 11 12 13 14 15 16; do
  "$GLSLC" --target-env=vulkan1.1 -O -I "$SRC" -DSTAGE_EFFECT=$e "$SRC/stage.frag" -o "$OUT/stage${e}.frag.spv"
  echo "  stage.frag [-DSTAGE_EFFECT=$e] -> stage${e}.frag.spv"
done
compile mesh.vert mesh.vert.spv
compile mesh.frag mesh.frag.spv
compile ribbon.vert ribbon.vert.spv
compile ribbon.frag ribbon.frag.spv
compile sprite.vert sprite.vert.spv
compile sprite.frag sprite.frag.spv
compile glowline.vert glowline.vert.spv
compile glowline.frag glowline.frag.spv
compile splat.vert splat.vert.spv
compile splat.frag splat.frag.spv
compile bright.frag bright.frag.spv
compile blur.frag blur.frag.spv
"$GLSLC" --target-env=vulkan1.1 -O -I "$SRC" -DPOST_CUBE=0 "$SRC/post.frag" -o "$OUT/postFlat.frag.spv"
"$GLSLC" --target-env=vulkan1.1 -O -I "$SRC" -DPOST_CUBE=1 "$SRC/post.frag" -o "$OUT/postCube.frag.spv"
echo "  post.frag [-DPOST_CUBE=0/1] -> postFlat.frag.spv, postCube.frag.spv"
rm -f "$OUT/post.frag.spv" "$OUT/stage.frag.spv"
echo "Shaders compiled to $OUT"
