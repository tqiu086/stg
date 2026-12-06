"""Pack the curated background pieces into one atlas texture plus a table the game reads.

Usage: python tools/build_bg_atlas.py
Reads  art/bg_curated.csv (id, role), art/bg_pieces.csv (size in m, png), spec/data/world_config.csv
       (BgMaskCell, BgDeckRim).
Writes art/export/bg_atlas.png       RGBA, ATLAS_PX wide (height: next power of two), pieces separated by PAD_PX of bled color
       art/export/bg_atlas.csv       one row per piece (loaded by the game as a DataTable)
       art/export/previews/bg_atlas_masks.png   platforms with their walkable mask, for checking

Table columns: Name (piece id), Category, Role, WidthM, HeightM (unrotated, 20 m per grid cell; the
game applies BgDecorScale to decor), U0, V0, U1, V1 (atlas UV rect, V down), MaskCols, MaskRows, Mask.
Mask (platforms only): MaskRows strings of MaskCols '0'/'1' joined by '/', top row first, one cell per
BgMaskCell meters. A cell is walkable when the deck covers it completely and it is at least BgDeckRim
in from any edge (the raised rim), so decorations placed on walkable cells sit on the deck.
Roles: platform; link (straight connector, used along lanes and between lanes); bridge (between
lanes only); junction (hub in the middle of a long bridge); spare (kept in the atlas, not placed);
decor.
"""
import csv
import os

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXPORT = os.path.join(ROOT, "art", "export")
ATLAS_PX = 2048        # atlas width; height is the next power of two that fits
PAD_PX = 8              # bled margin around each piece so mipmaps never mix neighbours
DECK_FILL = 0.97        # a mask cell is deck when this much of it is opaque


def world_config(name):
    with open(os.path.join(ROOT, "spec", "data", "world_config.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Name"] == name:
                return float(row["Value"])
    raise KeyError(name)


def shelf_pack(sizes, width):
    """Place (w, h) boxes in rows, tallest first. Returns {index: (x, y)} and the used height."""
    order = sorted(range(len(sizes)), key=lambda i: -sizes[i][1])
    pos, x, y, row_h = {}, 0, 0, 0
    for i in order:
        w, h = sizes[i]
        if x + w > width:
            x, y, row_h = 0, y + row_h, 0
        pos[i] = (x, y)
        x += w
        row_h = max(row_h, h)
    return pos, y + row_h


def walk_mask(alpha, w_m, h_m, cell_m, rim_m):
    """Walkable cells of a platform: fully covered by deck, eroded by the rim width."""
    cols, rows = max(1, int(w_m // cell_m)), max(1, int(h_m // cell_m))
    H, W = alpha.shape
    deck = np.zeros((rows, cols), bool)
    for r in range(rows):
        for c in range(cols):
            y0, y1 = int(r * cell_m / h_m * H), int((r + 1) * cell_m / h_m * H)
            x0, x1 = int(c * cell_m / w_m * W), int((c + 1) * cell_m / w_m * W)
            block = alpha[y0:max(y1, y0 + 1), x0:max(x1, x0 + 1)]
            deck[r, c] = (block > 0.5).mean() >= DECK_FILL
    return ndi.binary_erosion(deck, iterations=max(1, round(rim_m / cell_m)), border_value=0)


def main():
    curated = list(csv.DictReader(open(os.path.join(ROOT, "art", "bg_curated.csv"), encoding="utf-8")))
    pieces = {r["id"]: r for r in csv.DictReader(open(os.path.join(ROOT, "art", "bg_pieces.csv"), encoding="utf-8"))}
    cell_m = world_config("BgMaskCell")
    rim_m = world_config("BgDeckRim")

    images = [np.asarray(Image.open(os.path.join(ROOT, pieces[c["id"]]["file"])).convert("RGBA")) for c in curated]
    sizes = [(im.shape[1] + 2 * PAD_PX, im.shape[0] + 2 * PAD_PX) for im in images]
    pos, used_h = shelf_pack(sizes, ATLAS_PX)
    atlas_h = 1 << max(0, int(used_h - 1).bit_length())
    if atlas_h > ATLAS_PX:
        raise SystemExit(f"pieces need {used_h} px of height; raise ATLAS_PX")

    atlas = np.zeros((atlas_h, ATLAS_PX, 4), np.uint8)
    rows = []
    previews = []
    for i, (c, im) in enumerate(zip(curated, images)):
        x, y = pos[i]
        h, w = im.shape[:2]
        atlas[y + PAD_PX:y + PAD_PX + h, x + PAD_PX:x + PAD_PX + w] = im
        p = pieces[c["id"]]
        w_m, h_m = float(p["width_m"]), float(p["height_m"])
        mask_cols = mask_rows = 0
        mask = ""
        if c["role"] == "platform":
            m = walk_mask(im[..., 3] / 255.0, w_m, h_m, cell_m, rim_m)
            mask_rows, mask_cols = m.shape
            mask = "/".join("".join("1" if v else "0" for v in row) for row in m)
            previews.append((c["id"], im, m))
        rows.append([c["id"], p["category"], c["role"], w_m, h_m,
                     round((x + PAD_PX) / ATLAS_PX, 6), round((y + PAD_PX) / atlas_h, 6),
                     round((x + PAD_PX + w) / ATLAS_PX, 6), round((y + PAD_PX + h) / atlas_h, 6),
                     mask_cols, mask_rows, mask])

    # Bleed: every transparent texel takes the color of the nearest opaque one.
    opaque = atlas[..., 3] > 127
    _, (iy, ix) = ndi.distance_transform_edt(~opaque, return_indices=True)
    rgb = atlas[..., :3][iy, ix]
    atlas[..., :3] = np.where(atlas[..., 3:4] > 0, atlas[..., :3], rgb)

    os.makedirs(os.path.join(EXPORT, "previews"), exist_ok=True)
    Image.fromarray(atlas, "RGBA").save(os.path.join(EXPORT, "bg_atlas.png"))
    with open(os.path.join(EXPORT, "bg_atlas.csv"), "w", newline="", encoding="utf-8") as f:
        wr = csv.writer(f)
        wr.writerow(["Name", "Category", "Role", "WidthM", "HeightM", "U0", "V0", "U1", "V1",
                     "MaskCols", "MaskRows", "Mask"])
        wr.writerows(rows)

    # Mask preview: each platform with walkable cells tinted green.
    tiles = []
    for pid, im, m in previews:
        base = Image.fromarray(im, "RGBA").resize((im.shape[1] * 2, im.shape[0] * 2), Image.NEAREST)
        over = Image.new("RGBA", base.size, (0, 0, 0, 0))
        d = ImageDraw.Draw(over)
        ch, cw = base.height / m.shape[0], base.width / m.shape[1]
        for r in range(m.shape[0]):
            for c in range(m.shape[1]):
                if m[r, c]:
                    d.rectangle([c * cw, r * ch, (c + 1) * cw - 1, (r + 1) * ch - 1], fill=(60, 255, 90, 90))
        tiles.append(Image.alpha_composite(base, over))
    W = sum(t.width for t in tiles) + 10 * len(tiles)
    sheet = Image.new("RGBA", (W, max(t.height for t in tiles)), (30, 34, 44, 255))
    x = 0
    for t in tiles:
        sheet.paste(t, (x, 0), t)
        x += t.width + 10
    sheet.save(os.path.join(EXPORT, "previews", "bg_atlas_masks.png"))
    print(f"atlas {ATLAS_PX}x{atlas_h}px, {len(rows)} pieces, rows used {used_h}px -> art/export/bg_atlas.png/.csv")


main()
