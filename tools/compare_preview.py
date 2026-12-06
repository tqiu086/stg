"""Side-by-side: reference crop | Blender top preview | Blender 3/4 preview.

Usage: python tools/compare_preview.py <asset_id>
Reads art/manifest.yaml (ref, crop_box_px) and art/export/previews/<id>_{top,34}.png.
Writes art/export/previews/<id>_compare.png.
"""
import os
import sys

import yaml
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PREV = os.path.join(ROOT, "art", "export", "previews")
H = 512


def main():
    aid = sys.argv[1]
    m = yaml.safe_load(open(os.path.join(ROOT, "art", "manifest.yaml"), encoding="utf-8"))
    asset = next(e for g in m.values() if isinstance(g, list) for e in g if e.get("id") == aid)
    panels = []
    if asset.get("topdown_ref"):
        panels.append(("reference (top-down)", Image.open(os.path.join(ROOT, asset["topdown_ref"])).convert("RGB")))
    elif "ref" in asset and "crop_box_px" in asset:
        panels.append(("reference", Image.open(os.path.join(ROOT, asset["ref"])).convert("RGB").crop(tuple(asset["crop_box_px"]))))
    for tag in ("top", "34"):
        panels.append((f"blender {tag}", Image.open(os.path.join(PREV, f"{aid}_{tag}.png")).convert("RGB")))
    scaled = [(t, im.resize((round(im.width * H / im.height), H), Image.LANCZOS)) for t, im in panels]
    out = Image.new("RGB", (sum(im.width for _, im in scaled) + 10 * (len(scaled) - 1), H + 30), (40, 40, 40))
    d = ImageDraw.Draw(out)
    x = 0
    for t, im in scaled:
        out.paste(im, (x, 30))
        d.text((x + 8, 8), t, fill=(255, 220, 80))
        x += im.width + 10
    path = os.path.join(PREV, f"{aid}_compare.png")
    out.save(path)
    print(path)


main()
