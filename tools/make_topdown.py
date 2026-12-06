"""Derive a top-down reference image from a draft (for drafts not drawn straight down / nose up).

Usage: python tools/make_topdown.py <asset_id>
Reads art/manifest.yaml `topdown:` for the asset and writes art/refs/topdown/<id>_topdown.png
(the path the asset's `topdown_ref` points to; tools/make_cutout.py then uses it instead of `ref`).
Also writes <id>_topdown_compare.png (draft | result) for review.

topdown keys (pixels are in the draft):
  crop_box_px: [x0, y0, x1, y1]        region of the draft to use
  blank_boxes_px: [[x0, y0, x1, y1]]   painted black first (flames, labels, HUD frames)
  mirror_axis: {row: y} or {col: x}    symmetry line through the ship's center (e.g. its core)
  keep_half: top | bottom | left | right   the half that is kept and mirrored onto the other
  rotate_cw_deg: 0 | 90 | 180 | 270    final rotation so the nose points up
This is a reference for review, not a painting: it can only reuse what the draft shows.
"""
import os
import sys

import numpy as np
import yaml
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    aid = sys.argv[1]
    m = yaml.safe_load(open(os.path.join(ROOT, "art", "manifest.yaml"), encoding="utf-8"))
    asset = next(e for g in m.values() if isinstance(g, list) for e in g if e.get("id") == aid)
    t = asset["topdown"]
    src = Image.open(os.path.join(ROOT, asset["ref"])).convert("RGB")
    a = np.asarray(src).copy()
    for x0, y0, x1, y1 in t.get("blank_boxes_px", []):
        a[y0:y1, x0:x1] = 0

    x0, y0, x1, y1 = t["crop_box_px"]
    axis = t["mirror_axis"]
    half = t["keep_half"]
    if "row" in axis:
        r = int(axis["row"])
        k = min(r - y0, y1 - r)                    # symmetric extent around the axis
        keep = a[r - k:r, x0:x1] if half == "top" else a[r:r + k, x0:x1][::-1]
        out = np.concatenate([keep, keep[::-1]], axis=0)
    else:
        c = int(axis["col"])
        k = min(c - x0, x1 - c)
        keep = a[y0:y1, c - k:c] if half == "left" else a[y0:y1, c:c + k][:, ::-1]
        out = np.concatenate([keep, keep[:, ::-1]], axis=1)

    img = Image.fromarray(out)
    rot = int(t.get("rotate_cw_deg", 0)) % 360
    if rot:
        img = img.rotate(-rot, expand=True)
    path = os.path.join(ROOT, asset["topdown_ref"])
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path)

    # Review image: the draft (crop box) next to the derived top-down view.
    d = src.crop((x0, y0, x1, y1))
    h = 480
    d = d.resize((int(d.width * h / d.height), h))
    r_img = img.resize((int(img.width * h / img.height), h))
    cmp_img = Image.new("RGB", (d.width + r_img.width + 20, h), (40, 40, 40))
    cmp_img.paste(d, (0, 0))
    cmp_img.paste(r_img, (d.width + 20, 0))
    cmp_path = path.replace(".png", "_compare.png")
    cmp_img.save(cmp_path)
    print(f"wrote {path} ({img.width}x{img.height}) and {cmp_path}")


main()
