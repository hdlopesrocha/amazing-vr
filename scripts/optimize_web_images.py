#!/usr/bin/env python3
"""Create web-optimised WebP derivatives of the HD app screenshots.

Source : docs/screenshots/hd/*.png  (2400×1080 captures)
Output : docs/screenshots/web/screens/*.webp  (1920 px wide, quality 82)
         docs/screenshots/web/outputs/*.webp  (1600 px wide, quality 84)

The Vue site's `npm run sync` step copies these small files into web/public/media.
"""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SHOTS = ROOT / "docs" / "screenshots"
WEB = SHOTS / "web"
SCREENS_OUT = WEB / "screens"
OUTPUTS_OUT = WEB / "outputs"
SCREENS_OUT.mkdir(parents=True, exist_ok=True)
OUTPUTS_OUT.mkdir(parents=True, exist_ok=True)


def save_webp(src: Path, dst: Path, width: int, quality: int) -> None:
    im = Image.open(src).convert("RGB")
    if im.width > width:
        h = round(im.height * width / im.width)
        im = im.resize((width, h), Image.Resampling.LANCZOS)
    dst.parent.mkdir(parents=True, exist_ok=True)
    im.save(dst, "WEBP", quality=quality, method=6)
    print(f"  {src.name} -> {dst.relative_to(ROOT)} ({dst.stat().st_size / 1024:.0f} KB, {im.width}x{im.height})")


def main() -> None:
    total = 0
    print("Screens:")
    for src in sorted((SHOTS / "hd").glob("*.png")):
        dst = SCREENS_OUT / (src.stem + ".webp")
        save_webp(src, dst, 1920, 82)
        total += dst.stat().st_size
    print("Outputs:")
    for src_name, dst_name, width in [
        ("22_vr_stereo_clean.png", "vr_stereo.webp", 1600),
        ("20_output_360_equirect.png", "equirect_360.webp", 1600),
        ("21_output_fulldome.png", "fulldome.webp", 1600),
        ("01_controls_panel.png", "controls_panel.webp", 1600),
    ]:
        dst = OUTPUTS_OUT / dst_name
        save_webp(SHOTS / src_name, dst, width, 84)
        total += dst.stat().st_size
    print(f"Total WebP media: {total / 1024 / 1024:.2f} MB")


if __name__ == "__main__":
    main()
