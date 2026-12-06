"""Cut an asset out of its reference sheet: transparent texture, hull outline, optional emissive mask.

Usage: python tools/make_cutout.py <asset_id> [--debug]
Reads art/manifest.yaml: ref, crop_box_px, and an optional `cutout:` block (keys below).
Writes to art/refs/cutouts/:
  <id>.png           RGBA, cropped to the hull bounding box, resized to TEXTURE_SIZE (power of two,
                     so Unreal can mip it; UVs map the bbox to 0..1 so the resize is undone)
  <id>_outline.json  hull outline in 0..1 bbox coordinates (u right, v up = ship forward),
                     plus the bbox aspect (width / length) for aspect-correct sizing
  <id>_emissive.png  (if cutout.emissive is set) glow colors inside the hull, black elsewhere
  <id>_debug.png     (--debug) crop with the outline (green) and emissive pixels (magenta)

Hull mask = pixels brighter than value_min that are not flame-colored, opened by open_px (removes
thin grid lines), largest component, closed, holes filled, optionally mirrored about the center line.

cutout keys (defaults in DEFAULTS): value_min, flame_sat_min, flame_value_min, flame_hue (list of
[lo, hi] hue ranges 0..1), open_px / close_px (at the reference's own resolution), symmetrize, min_part_fraction, ground_row_px,
emissive: {hue: [[lo, hi], ...], sat_min, value_min}
"""
import json
import os
import sys

import numpy as np
import yaml
from PIL import Image, ImageDraw
from scipy import ndimage
from skimage import measure

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, "art", "refs", "cutouts")
UPSCALE = 4               # work at 4x the (small) reference resolution for smoother outlines
TEXTURE_SIZE = 512
OUTLINE_TOLERANCE_PX = 2.0

DEFAULTS = {
    "value_min": 0.22,          # hull is brighter than the black background
    "flame_sat_min": 0.18,      # player sheet: orange glow S 0.2-0.6 (hull paint S < 0.12)
    "flame_value_min": 0.0,
    "flame_hue": [[0.02, 0.17]],
    "open_px": 1,
    "close_px": 1,
    "symmetrize": True,
    "min_part_fraction": 1.0,   # keep components at least this fraction of the largest (1.0 = largest only)
    "keep_holes_over_px": None,  # holes larger than this (px^2 at the ref's own scale) stay open, e.g. cup handles
    "ground_row_px": None,      # object stands on a surface: below this crop row, keep only the columns
                                # the object occupies just above it (cuts away shelves/floors)
    "emissive": None,
}


def load_asset(asset_id):
    m = yaml.safe_load(open(os.path.join(ROOT, "art", "manifest.yaml"), encoding="utf-8"))
    for key, group in m.items():
        if isinstance(group, list):
            for e in group:
                if e.get("id") == asset_id:
                    return e
    raise KeyError(asset_id)


def hue_in(h, ranges):
    out = np.zeros_like(h, dtype=bool)
    for lo, hi in ranges:
        out |= (h >= lo) & (h <= hi)
    return out


def hull_mask(hsv, p):
    h, s, v = hsv[..., 0], hsv[..., 1], hsv[..., 2]
    flame = (s > p["flame_sat_min"]) & (v >= p["flame_value_min"]) & hue_in(h, p["flame_hue"])
    mask = (v > p["value_min"]) & ~flame
    if p.get("ground_row_px") is not None:
        g = int(p["ground_row_px"] * UPSCALE)
        # Probe the object's columns just above the ground with a firmer brightness cut: faint
        # reflections near the surface pass value_min but are not the object.
        probe = (v > max(p["value_min"], 0.2)) & ~flame
        cols = np.where(probe[max(0, g - 2 * UPSCALE):g].sum(axis=0) >= UPSCALE)[0]
        below = np.zeros_like(mask)
        if len(cols):
            # The object's run around the center column only (neighbours on the shelf are dropped).
            center = mask.shape[1] // 2
            runs = np.split(cols, np.where(np.diff(cols) > UPSCALE)[0] + 1)
            run = min(runs, key=lambda r: 0 if r[0] <= center <= r[-1] else min(abs(r[0] - center), abs(r[-1] - center)))
            below[g:, run[0]:run[-1] + 1] = True
        mask[g:] &= below[g:]
    if p["open_px"] > 0:
        mask = ndimage.binary_opening(mask, iterations=int(p["open_px"] * UPSCALE))
    labels, n = ndimage.label(mask)
    if n == 0:
        raise RuntimeError("no hull found; check crop_box_px and thresholds")
    # Keep every sizeable piece (dark ornament can split a hull), drop specks.
    sizes = ndimage.sum(mask, labels, range(1, n + 1))
    keep = [i + 1 for i, sz in enumerate(sizes) if sz >= p["min_part_fraction"] * sizes.max()]
    mask = np.isin(labels, keep)
    if p["close_px"] > 0:
        mask = ndimage.binary_closing(mask, iterations=int(p["close_px"] * UPSCALE))
    filled = ndimage.binary_fill_holes(mask)
    if p.get("keep_holes_over_px"):
        holes = filled & ~mask
        hl, hn = ndimage.label(holes)
        if hn:
            sizes = ndimage.sum(holes, hl, range(1, hn + 1))
            big = [i + 1 for i, sz in enumerate(sizes) if sz > p["keep_holes_over_px"] * UPSCALE * UPSCALE]
            filled &= ~np.isin(hl, big)
    return filled


def symmetrize(mask):
    """Average the mask with its mirror about the bbox center column (the ship's center line)."""
    cols = np.where(mask.any(axis=0))[0]
    cx2 = cols[0] + cols[-1]                  # 2 * center column
    w = mask.shape[1]
    mirrored = np.zeros_like(mask)
    xs = np.arange(w)
    src = cx2 - xs
    ok = (src >= 0) & (src < w)
    mirrored[:, xs[ok]] = mask[:, src[ok]]
    return ((mask.astype(np.float32) + mirrored) / 2.0) >= 0.5


def main():
    asset_id = sys.argv[1]
    debug = "--debug" in sys.argv
    asset = load_asset(asset_id)
    p = dict(DEFAULTS)
    p.update(asset.get("cutout") or {})

    ref = asset.get("topdown_ref") or asset["ref"]
    sheet = Image.open(os.path.join(ROOT, ref)).convert("RGB")
    box = asset.get("crop_box_px") or [0, 0, sheet.width, sheet.height]
    crop = sheet.crop(tuple(box))
    crop = crop.resize((crop.width * UPSCALE, crop.height * UPSCALE), Image.LANCZOS)
    rgb = np.asarray(crop)
    hsv = np.asarray(crop.convert("HSV"), dtype=np.float32) / 255.0

    mask = hull_mask(hsv, p)
    if p["symmetrize"]:
        mask = symmetrize(mask)
    rows, cols = np.where(mask.any(axis=1))[0], np.where(mask.any(axis=0))[0]
    r0, r1, c0, c1 = rows[0], rows[-1] + 1, cols[0], cols[-1] + 1
    mask_c = mask[r0:r1, c0:c1]
    rgb_c = rgb[r0:r1, c0:c1]
    hsv_c = hsv[r0:r1, c0:c1]
    os.makedirs(OUT_DIR, exist_ok=True)

    # Bleed hull colors into the transparent area so mips/filtering do not darken the edge.
    _, (iy, ix) = ndimage.distance_transform_edt(~mask_c, return_indices=True)
    bled = rgb_c[iy, ix]
    alpha = (ndimage.gaussian_filter(mask_c.astype(np.float32), 0.7) * 255).astype(np.uint8)
    tex = Image.fromarray(np.dstack([bled, alpha]), "RGBA").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.LANCZOS)
    tex_path = os.path.join(OUT_DIR, f"{asset_id}.png")
    tex.save(tex_path)
    written = [tex_path]

    glow = None
    if p["emissive"]:
        e = p["emissive"]
        glow = mask_c & hue_in(hsv_c[..., 0], e["hue"]) & (hsv_c[..., 1] >= e["sat_min"]) & (hsv_c[..., 2] >= e["value_min"])
        soft = ndimage.gaussian_filter(glow.astype(np.float32), 1.0)[..., None]
        emis = (rgb_c.astype(np.float32) * np.clip(soft * 1.5, 0, 1)).astype(np.uint8)
        emis_path = os.path.join(OUT_DIR, f"{asset_id}_emissive.png")
        Image.fromarray(emis, "RGB").resize((TEXTURE_SIZE, TEXTURE_SIZE), Image.LANCZOS).save(emis_path)
        written.append(emis_path)

    # Outline: longest contour of the padded mask, simplified, in 0..1 bbox coords (v up).
    padded = np.pad(mask_c, 1)
    contours = sorted(measure.find_contours(padded.astype(np.float32), 0.5), key=len, reverse=True)
    h, w = mask_c.shape

    def to_uv(c):
        c = measure.approximate_polygon(c, tolerance=OUTLINE_TOLERANCE_PX)
        uv = [[(x - 1) / (w - 1), 1.0 - (r - 1) / (h - 1)] for r, x in c[:-1]]
        return [[min(max(u, 0.0), 1.0), min(max(v, 0.0), 1.0)] for u, v in uv]

    pts = to_uv(contours[0])
    # Inner loops (kept holes): contours around background enclosed by the hull.
    holes_uv = []
    if p.get("keep_holes_over_px"):
        for c in contours[1:]:
            r, x = int(c[:, 0].mean()), int(c[:, 1].mean())
            if len(c) > 8 * UPSCALE and not padded[min(max(r, 0), padded.shape[0] - 1), min(max(x, 0), padded.shape[1] - 1)]:
                holes_uv.append(to_uv(c))
    outline = {"asset_id": asset_id, "aspect_w_over_l": w / h, "bbox_px_at_upscale": [int(c0), int(r0), int(c1), int(r1)],
               "upscale": UPSCALE, "points_uv": pts, "holes_uv": holes_uv, "has_emissive": glow is not None}
    outline_path = os.path.join(OUT_DIR, f"{asset_id}_outline.json")
    json.dump(outline, open(outline_path, "w", encoding="utf-8"), indent=1)
    written.append(outline_path)
    glow_pct = f", emissive {100.0 * glow.sum() / max(1, mask_c.sum()):.1f}% of hull" if glow is not None else ""
    print("\n".join(f"wrote {x}" for x in written))
    print(f"hull bbox {w}x{h} px (x{UPSCALE}), aspect w/l {w / h:.3f}, {len(pts)} outline points, {len(holes_uv)} holes{glow_pct}")

    if debug:
        dbg = Image.fromarray(rgb_c).convert("RGB")
        if glow is not None:
            arr = np.asarray(dbg).copy()
            arr[glow] = (255, 0, 255)
            dbg = Image.fromarray(arr)
        d = ImageDraw.Draw(dbg)
        for loop in [pts] + holes_uv:
            d.line([(u * (w - 1), (1 - v) * (h - 1)) for u, v in loop + loop[:1]], fill=(0, 255, 0), width=2)
        dbg_path = os.path.join(OUT_DIR, f"{asset_id}_debug.png")
        dbg.save(dbg_path)
        print(f"wrote {dbg_path}")


main()
