"""Background art prep: cut the bg sprite sheets into transparent pieces, measure them, build a star tile.

Usage:
  python tools/slice_bg_sheets.py              # all stages
  python tools/slice_bg_sheets.py sheets       # pieces + art/bg_pieces.csv + contact/debug sheets
  python tools/slice_bg_sheets.py starfield    # starfield_tile.png + 3-tile preview + 1:1 seam crop
  python tools/slice_bg_sheets.py curated      # contact sheet of the ids listed in art/bg_curated.csv
Requires Pillow, numpy, scipy.

Outputs in art/refs/cutouts/bg/:
  {platforms,connectors,decor}/<id>.png   RGBA, trimmed to the alpha bounding box
  contact_<category>.png                  every piece on a checkerboard, labeled with id and size in m
  debug_<category>.png                    the sheet with detected grid lines and piece boxes
  starfield_tile.png (+ _preview_3x.png, _seam_1to1.png), contact_curated.png
and art/bg_pieces.csv: id, category, width_m, height_m, file   (1 grid cell = CELL_M meters; width is
image x, height is image y). One cell size per sheet, because the art has square pixels: the mean of
the x and y grid periods, or the more regular axis when they disagree by more than CELL_AGREE.

Sheet method:
 1. Grid. Per axis, take the median brightness of the dark (background) pixels in each row/column; grid
    lines are the peaks of that profile. Period and phase = least-squares fit of the peak positions to
    a + k*period. Lines are removed where they really are, since the hand-drawn connector grid is uneven.
 2. Grid lines are removed locally: thin (< LINE_THICK px), straight (>= LINE_RUN px), dimmer than the
    pieces. They are replaced by a grey opening across the line, so a piece edge crossing a line keeps
    its shape. Solid piece bodies are never touched.
 3. Alpha = smoothstep of brightness from the background noise floor to floor + RAMP. Enclosed regions
    are filled (dark panel details) unless they are as dark as the background, or nearly so and either
    large or crossed by a grid line (truss gaps, ring holes); those stay fully transparent. On sheets
    with trim_stubs, thin low-alpha protrusions (grid stubs touching a piece) are cut off.
 4. Pieces are told apart by their bodies (brighter than SEP_V, 1 px glow bridges opened, small
    grouping distance); every soft fringe pixel within FRINGE_PX goes to the nearest body, so
    neighbours do not merge through their shadows. Tiny pieces are dropped. Each piece keeps only its
    own soft fringe; fully transparent texels get the nearest opaque color for clean mipmaps.
 Ids are <category>_rRR_cCC from the grid cell under the piece center, so they are stable across reruns.

Star-field method: the photo is only 598 px tall, so cropping a cluster-free band and scaling it to
2048 px would blow every star up 4-12x. Instead the tile is rebuilt from the photo at native scale:
background = photo background color + periodic low-frequency noise + grain (both match the photo's
statistics); stars = the photo's own stars from outside the central cluster, stamped at random
positions with wrap-around at the photo's star density. It tiles in both directions by construction.
"""
import csv
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as ndi
from scipy.signal import find_peaks

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "art", "refs", "cutouts", "bg")
CSV_PATH = os.path.join(ROOT, "art", "bg_pieces.csv")
CURATED_PATH = os.path.join(ROOT, "art", "bg_curated.csv")
CELL_M = 20.0                 # 1 grid cell = 20 m (user rule, 2026-11-18)
CELL_AGREE = 0.05             # x and y grid periods within 5%: use their mean as the cell size

BG_MAX_V = 60                 # pixels darker than this count as background when profiling the grid
RAMP = 32                     # alpha ramp width in 0-255 brightness above the noise floor
CORE_V = 70                   # brightness that is certainly piece body (never touched by line removal)
LINE_THICK = 7                # grid lines are thinner than this (px, across the line)
LINE_RUN = 21                 # ...and run straight for at least this long
LINE_CONTRAST = 5             # ...and are at least this much brighter than their surroundings
LINE_MAX_V = 80               # ...and never brighter than this (pieces are)
SEP_V = 50                    # piece bodies are brighter than this; used only to tell pieces apart
FRINGE_PX = 4                 # soft fringe up to this far from a body belongs to that body

SHEETS = {
    # category: sheet, grouping distance px, min piece area px, keep enclosed holes over this many px
    "platforms": dict(ref="art/refs/bg_platforms.jpg", group=1, min_area=400, hole_px=60, trim_stubs=True, id="platform"),
    "connectors": dict(ref="art/refs/bg_connectors.jpg", group=2, min_area=250, hole_px=40, trim_stubs=True, id="connector"),
    "decor": dict(ref="art/refs/bg_decor.jpg", group=1, min_area=20, hole_px=20, trim_stubs=False, id="decor"),
}

STAR = dict(src="art/refs/bg_starfield.jpg", size=2048, seed=7,
            cluster_center=(480, 320), cluster_axes=(330, 210),   # px ellipse excluded as star source
            bg_gain=0.65, star_gain=0.55, knee=0.45)


def rel(p):
    return os.path.relpath(p, ROOT).replace("\\", "/")


def font(size):
    try:
        return ImageFont.load_default(size=size)
    except TypeError:
        return ImageFont.load_default()


# ---------------------------------------------------------------------------------------- grid
def grid_axis(v, axis):
    """Line positions, half-widths and the fitted (period, phase) along one axis.
    axis=0: horizontal lines (positions are rows); axis=1: vertical lines (positions are columns)."""
    bg = v < BG_MAX_V
    vals = np.where(bg, v, np.nan)
    with np.errstate(all="ignore"):
        import warnings
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", RuntimeWarning)
            prof = np.nanmedian(vals, axis=1 - axis)
    count = bg.sum(axis=1 - axis)
    prof = np.where(count >= 8, prof, np.nan)
    prof = np.nan_to_num(prof, nan=np.nanmedian(prof))
    base = ndi.median_filter(prof, size=9, mode="nearest")
    p = prof - base
    span = np.percentile(p, 99) - np.percentile(p, 50)
    peaks, _ = find_peaks(p, prominence=max(2.0, 0.25 * span), distance=5)
    if len(peaks) < 3:
        raise RuntimeError(f"grid not found on axis {axis}")
    # Seed period = strongest autocorrelation peak of the profile (harmonics score lower), then the
    # median of peak spacings near it, then a least-squares fit of the peak positions.
    ac = np.correlate(p, p, "full")[len(p) - 1:]
    ac = ac / ac[0]
    lags = [i for i in range(6, min(90, len(ac) - 1)) if ac[i] >= ac[i - 1] and ac[i] >= ac[i + 1]]
    best = max(ac[i] for i in lags)
    m = float(min(i for i in lags if ac[i] >= 0.75 * best))     # smallest strong lag, not a harmonic
    d = np.diff(peaks)
    good = d[(d > 0.75 * m) & (d < 1.3 * m)]
    m = float(np.median(good)) if len(good) else m
    k = np.round((peaks - peaks[0]) / m)
    keep = np.abs(peaks - (peaks[0] + k * m)) < 0.35 * m          # drop spurious peaks between lines
    for kk in np.unique(k[keep]):                                 # one line per grid index: the strongest
        same = np.nonzero(keep & (k == kk))[0]
        if len(same) > 1:
            keep[same] = False
            keep[same[np.argmax(p[peaks[same]])]] = True
    period, phase = np.polyfit(k[keep], peaks[keep], 1)
    # Half-width of each real line: neighbours above half the peak height.
    lines = []
    for pos in peaks[keep]:
        half = p[pos] / 2
        lo = pos
        while lo - 1 >= 0 and pos - lo < 3 and p[lo - 1] > half:
            lo -= 1
        hi = pos
        while hi + 1 < len(p) and hi - pos < 3 and p[hi + 1] > half:
            hi += 1
        lines.append((lo, hi))
    kept = np.sort(peaks[keep])
    gaps = np.diff(kept)[np.abs(np.diff(kept) - period) < 0.4 * period]
    cv = float(gaps.std() / period) if len(gaps) > 1 else 1.0      # how regular this axis is
    return lines, float(period), float(phase % period), cv


def remove_grid(rgb, v, hlines, vlines):
    """Remove grid lines locally (the hand-drawn grids drift, so global positions are not enough).
    A grid line is a thin bright run that a grey opening across it removes, that continues straight
    for LINE_RUN px (or at least 4 px when it lies on a grid line found by grid_axis, e.g. inside
    truss gaps), and that is dimmer than the pieces. It is replaced by that opening, which keeps
    piece edges crossing the line."""
    img = rgb.astype(np.float32)
    core = ndi.binary_dilation(v > CORE_V, iterations=1)
    clean = img.copy()
    line_mask = np.zeros(v.shape, bool)
    on_row = np.zeros(v.shape, bool)
    for (a, b) in hlines:
        on_row[max(0, a - 1):b + 2, :] = True
    on_col = np.zeros(v.shape, bool)
    for (a, b) in vlines:
        on_col[:, max(0, a - 1):b + 2] = True
    for across, along, on_grid in (((LINE_THICK, 1), (1, LINE_RUN), on_row),
                                   ((1, LINE_THICK), (LINE_RUN, 1), on_col)):
        opened = np.dstack([ndi.grey_opening(img[..., c], size=across) for c in range(3)])
        resp = v - opened.max(2)
        m = (resp > LINE_CONTRAST) & (v < LINE_MAX_V)
        # Long straight runs anywhere, or short runs (inside truss gaps) on a detected grid line.
        short = ndi.binary_opening(m, structure=np.ones(tuple(min(n, 4) for n in along), bool))
        m = ndi.binary_opening(m, structure=np.ones(along, bool)) | (short & on_grid)
        m = ndi.binary_dilation(m, structure=np.ones(across, bool)) & ~core
        clean[m] = np.minimum(clean[m], opened[m])
        line_mask |= m
    return clean, line_mask, core


# ---------------------------------------------------------------------------------------- slicing
def slice_sheet(cat, cfg):
    sheet = Image.open(os.path.join(ROOT, cfg["ref"])).convert("RGB")
    rgb = np.asarray(sheet)
    v = rgb.max(2).astype(np.float32)
    hlines, py, oy, cvy = grid_axis(v, 0)
    vlines, px, ox, cvx = grid_axis(v, 1)
    # The art itself uses square pixels (round pods are round in px), so one cell size per sheet:
    # the mean when the axes agree, else the more regular axis (the connector y lines are hand-drawn
    # and drift between 33 and 47 px).
    if abs(px - py) / min(px, py) <= CELL_AGREE:
        cell = (px + py) / 2
        cell_note = "mean of x and y"
    else:
        cell = px if cvx <= cvy else py
        cell_note = f"{'x' if cvx <= cvy else 'y'} axis (x {px:.2f} spread {cvx:.0%}, y {py:.2f} spread {cvy:.0%})"
    clean, line_mask, core = remove_grid(rgb, v, hlines, vlines)
    vc = clean.max(2)

    # Noise floor = what is left of the background after line removal, away from any piece.
    far = ~ndi.binary_dilation(vc > 45, iterations=6)
    floor = float(np.clip(np.percentile(vc[far], 99), 6, 40))
    t = np.clip((vc - floor) / RAMP, 0, 1)
    alpha = t * t * (3 - 2 * t)

    # Separate pieces on their bodies (bright, 1 px bridges of glow opened), then hand every soft
    # fringe pixel to the nearest body, so neighbours never merge through their shadows.
    seed = ndi.binary_opening(vc > SEP_V, iterations=1) | core
    seeds, _ = ndi.label(ndi.binary_dilation(seed, iterations=cfg["group"]))
    seeds = seeds * seed
    dist, (iy, ix) = ndi.distance_transform_edt(seeds == 0, return_indices=True)
    owner = np.where(dist <= FRINGE_PX, seeds[iy, ix], 0)
    solid = ndi.binary_closing(alpha > 0.5, iterations=1) | core
    pieces = []
    for i, sl in enumerate(ndi.find_objects(owner), start=1):
        if sl is None:
            continue
        # Work in a padded window around the piece.
        y0, y1 = max(0, sl[0].start - 4), min(v.shape[0], sl[0].stop + 4)
        x0, x1 = max(0, sl[1].start - 4), min(v.shape[1], sl[1].stop + 4)
        g = owner[y0:y1, x0:x1] == i
        if (seeds[y0:y1, x0:x1] == i).sum() < cfg["min_area"]:
            continue
        m = solid[y0:y1, x0:x1] & g
        filled = ndi.binary_fill_holes(m)
        holes_out = np.zeros_like(m)
        holes, hn = ndi.label(filled & ~m)
        for h in range(1, hn + 1):
            hm = holes == h
            med = np.median(vc[y0:y1, x0:x1][hm])
            crossed = line_mask[y0:y1, x0:x1][hm].sum() >= 3
            if med < floor + 6 or (med < floor + 12 and (hm.sum() >= cfg["hole_px"] or crossed)):
                filled[hm] = False                      # real hole: stays transparent
                holes_out[hm & ~ndi.binary_dilation(m, iterations=1)] = True
        a = alpha[y0:y1, x0:x1].copy()
        a = np.maximum(a, ndi.binary_erosion(filled, iterations=1).astype(np.float32))
        a[~(ndi.binary_dilation(filled, iterations=2) & g)] = 0    # only this piece's own fringe
        a = ndi.gaussian_filter(a, 0.5) * (ndi.binary_dilation(filled, iterations=3) & g)
        a[holes_out] = 0                                           # nothing left inside real holes
        if cfg["trim_stubs"]:                                      # 1-2 px grid stubs on the fringe
            a[(a < 0.6) & ~ndi.binary_opening(a > 0.05, iterations=1)] = 0
        a[a < 0.02] = 0
        ys, xs = np.nonzero(a)
        ty0, ty1, tx0, tx1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        a = a[ty0:ty1, tx0:tx1]
        col = clean[y0 + ty0:y0 + ty1, x0 + tx0:x0 + tx1]          # original pixels minus grid lines
        opaque = a > 0.5
        if opaque.any():
            _, (iy, ix) = ndi.distance_transform_edt(~opaque, return_indices=True)
            col = np.where((a == 0)[..., None], col[iy, ix], col)
        box = (x0 + tx0, y0 + ty0, x0 + tx1, y0 + ty1)
        pieces.append(dict(box=box, rgba=np.dstack([np.clip(col, 0, 255), a * 255]).astype(np.uint8)))

    # Stable ids from the grid cell under the piece center.
    used = {}
    for p in pieces:
        bx0, by0, bx1, by1 = p["box"]
        r = int(np.floor(((by0 + by1) / 2 - oy) / py))
        c = int(np.floor(((bx0 + bx1) / 2 - ox) / px))
        base = f"{cfg['id']}_r{r:02d}_c{c:02d}"
        k = used.get(base, 0)
        used[base] = k + 1
        p["id"] = base if k == 0 else f"{base}{chr(ord('a') + k)}"
        h, w = p["rgba"].shape[:2]
        p["w_m"] = round(w / cell * CELL_M, 1)
        p["h_m"] = round(h / cell * CELL_M, 1)
    pieces.sort(key=lambda p: p["id"])

    out_dir = os.path.join(OUT, cat)
    os.makedirs(out_dir, exist_ok=True)
    for f in os.listdir(out_dir):
        if f.endswith(".png"):
            os.remove(os.path.join(out_dir, f))
    for p in pieces:
        p["file"] = os.path.join(out_dir, p["id"] + ".png")
        Image.fromarray(p["rgba"], "RGBA").save(p["file"])

    write_debug(cat, sheet, hlines, vlines, pieces)
    contact_sheet([(p["id"], p["w_m"], p["h_m"], p["rgba"]) for p in pieces],
                  os.path.join(OUT, f"contact_{cat}.png"), f"{cat}: {len(pieces)} pieces "
                  f"(1 cell = {cell:.2f} px = {CELL_M:g} m)")
    print(f"{cat}: grid x {px:.2f} px, y {py:.2f} px -> cell {cell:.2f} px from {cell_note}; "
          f"noise floor {floor:.0f}, {len(pieces)} pieces -> {rel(out_dir)}")
    return dict(cat=cat, cell=cell, pieces=pieces)


def write_debug(cat, sheet, hlines, vlines, pieces):
    scale = 2 if sheet.width < 800 else 1
    dbg = sheet.resize((sheet.width * scale, sheet.height * scale), Image.NEAREST)
    d = ImageDraw.Draw(dbg)
    for (a, b) in hlines:
        y = (a + b) / 2 * scale
        d.line([(0, y), (dbg.width, y)], fill=(160, 40, 40))
    for (a, b) in vlines:
        x = (a + b) / 2 * scale
        d.line([(x, 0), (x, dbg.height)], fill=(160, 40, 40))
    f = font(10)
    for p in pieces:
        x0, y0, x1, y1 = [c * scale for c in p["box"]]
        d.rectangle([x0, y0, x1 - 1, y1 - 1], outline=(0, 255, 0))
        d.text((x0 + 2, y0 + 1), p["id"].split("_", 1)[1], fill=(255, 255, 0), font=f)
    dbg.save(os.path.join(OUT, f"debug_{cat}.png"))


def contact_sheet(items, path, title, cell=170, cols=8):
    """items: (id, w_m, h_m, rgba array). Pieces are fit to the cell; labels give the real size."""
    lab = 30
    rows = max(1, (len(items) + cols - 1) // cols)
    W, H = cols * cell, rows * (cell + lab) + 34
    sheet = Image.new("RGB", (W, H), (22, 24, 30))
    d = ImageDraw.Draw(sheet)
    d.text((8, 8), title, fill=(230, 230, 230), font=font(16))
    chk = np.indices((cell, cell)).sum(0) // 10 % 2
    checker = Image.fromarray(np.where(chk[..., None], [46, 50, 60], [34, 37, 45]).astype(np.uint8))
    f = font(11)
    for i, (pid, w_m, h_m, rgba) in enumerate(items):
        cx, cy = (i % cols) * cell, 34 + (i // cols) * (cell + lab)
        sheet.paste(checker, (cx, cy))
        im = Image.fromarray(rgba, "RGBA")
        s = min((cell - 10) / im.width, (cell - 10) / im.height, 4.0)
        im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.LANCZOS)
        sheet.paste(im, (cx + (cell - im.width) // 2, cy + (cell - im.height) // 2), im)
        d.rectangle([cx, cy, cx + cell - 1, cy + cell - 1], outline=(70, 75, 90))
        d.text((cx + 4, cy + cell + 2), pid, fill=(235, 235, 235), font=f)
        d.text((cx + 4, cy + cell + 15), f"{w_m:g} x {h_m:g} m", fill=(150, 200, 255), font=f)
    sheet.save(path)


def run_sheets():
    results = [slice_sheet(cat, cfg) for cat, cfg in SHEETS.items()]
    with open(CSV_PATH, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["id", "category", "width_m", "height_m", "file"])
        for r in results:
            for p in r["pieces"]:
                w.writerow([p["id"], r["cat"], p["w_m"], p["h_m"], rel(p["file"])])
    print(f"wrote {rel(CSV_PATH)}: {sum(len(r['pieces']) for r in results)} rows")


# ---------------------------------------------------------------------------------------- curated
def run_curated():
    if not os.path.exists(CURATED_PATH):
        print(f"no {rel(CURATED_PATH)} yet")
        return
    pieces = {r["id"]: r for r in csv.DictReader(open(CSV_PATH, encoding="utf-8"))}
    chosen = list(csv.DictReader(open(CURATED_PATH, encoding="utf-8")))
    missing = [c["id"] for c in chosen if c["id"] not in pieces]
    if missing:
        raise SystemExit(f"curated ids not in bg_pieces.csv: {missing}")
    items = []
    for c in chosen:
        p = pieces[c["id"]]
        rgba = np.asarray(Image.open(os.path.join(ROOT, p["file"])).convert("RGBA"))
        items.append((p["id"], float(p["width_m"]), float(p["height_m"]), rgba))
    by_cat = {}
    for c in chosen:
        by_cat[pieces[c["id"]]["category"]] = by_cat.get(pieces[c["id"]]["category"], 0) + 1
    contact_sheet(items, os.path.join(OUT, "contact_curated.png"),
                  "curated: " + ", ".join(f"{k} {v}" for k, v in by_cat.items()))
    print(f"curated: {len(items)} pieces {by_cat}")


# ---------------------------------------------------------------------------------------- star field
def periodic_noise(size, rng, sigma_px):
    """Unit-std noise that wraps in both directions (built in the Fourier domain)."""
    f = np.fft.fftfreq(size)
    fy, fx = np.meshgrid(f, f, indexing="ij")
    filt = np.exp(-(fx ** 2 + fy ** 2) * (2 * np.pi * sigma_px) ** 2 / 2)
    n = np.real(np.fft.ifft2(np.fft.fft2(rng.standard_normal((size, size))) * filt))
    return n / n.std()


def run_starfield():
    cfg = STAR
    rng = np.random.default_rng(cfg["seed"])
    img = np.asarray(Image.open(os.path.join(ROOT, cfg["src"])).convert("RGB"), dtype=np.float32) / 255
    H, W = img.shape[:2]
    small = ndi.median_filter(img[::4, ::4], size=(9, 9, 1))
    bg = ndi.zoom(small, (H / small.shape[0], W / small.shape[1], 1), order=1)[:H, :W]
    S = np.clip(img - bg, 0, None)
    lum = S.max(2)
    resid = (img - bg).max(2)
    sigma = 1.4826 * np.median(np.abs(resid - np.median(resid)))
    thr = 5 * sigma

    yy, xx = np.mgrid[0:H, 0:W]
    (ccx, ccy), (ax, ay) = cfg["cluster_center"], cfg["cluster_axes"]
    cluster = ((xx - ccx) / ax) ** 2 + ((yy - ccy) / ay) ** 2 < 1
    comp, _ = ndi.label(lum > thr * 0.6)
    rmax = 30
    valid = ~cluster
    valid[:rmax, :] = valid[-rmax:, :] = valid[:, :rmax] = valid[:, -rmax:] = False
    stars = []
    areas = ndi.sum(np.ones_like(lum), comp, index=np.arange(comp.max() + 1))
    # One peak per star component (its brightest pixel): halo noise maxima must not split a star.
    best = ndi.maximum_position(lum, comp, index=np.arange(1, comp.max() + 1))
    peaks = np.zeros(lum.shape, bool)
    for (by, bx) in best:
        peaks[by, bx] = lum[by, bx] > thr
    for y, x in zip(*np.nonzero(peaks & valid)):
        pv, area = lum[y, x], areas[comp[y, x]]
        r = int(np.clip(2.5 + 1.3 * np.sqrt(area), 3, rmax))
        if pv > 0.6:
            r = max(r, 18)                                        # keep the diffraction spikes
        sl = (slice(y - r, y + r + 1), slice(x - r, x + r + 1))
        cs = comp[sl]
        own = ndi.binary_dilation(cs == comp[y, x], iterations=2) & ((cs == 0) | (cs == comp[y, x]))
        own = ndi.gaussian_filter(own.astype(np.float32), 0.7)
        d = np.hypot(*np.mgrid[-r:r + 1, -r:r + 1]) / r
        win = np.clip(1 - d ** 2, 0, 1) ** 2
        stars.append(S[sl] * (own * win)[..., None])
    density = len(stars) / valid.sum()

    # Background: photo's background color + periodic low-frequency variation + grain.
    out_bg = np.median(bg[~cluster], axis=0)
    var_std = (bg[~cluster].mean(1)).std()
    grain_std = np.array([1.4826 * np.median(np.abs((img - bg)[..., c] - np.median((img - bg)[..., c])))
                          for c in range(3)])
    N = cfg["size"]
    low = periodic_noise(N, rng, 120)
    tile = out_bg[None, None, :] * (1 + low[..., None] * min(0.35, var_std / out_bg.mean()))
    tile = tile + rng.standard_normal((N, N, 3)) * grain_std * 0.8
    tile *= cfg["bg_gain"]

    layer = np.zeros((N, N, 3), np.float32)
    count = int(round(density * N * N))
    for i in rng.integers(0, len(stars), count):
        p = stars[i]
        if rng.random() < 0.5:
            p = p[:, ::-1]
        if rng.random() < 0.5:
            p = p[::-1]
        r = p.shape[0] // 2
        ty, tx = rng.integers(0, N, 2)
        ys = (ty + np.arange(-r, r + 1)) % N
        xs = (tx + np.arange(-r, r + 1)) % N
        layer[np.ix_(ys, xs)] += p
    layer *= cfg["star_gain"]
    k = cfg["knee"]
    layer = np.where(layer > k, k + (1 - k) * (1 - np.exp(-(layer - k) / (1 - k) * 1.5)) * 0.6, layer)
    out = np.clip(tile + layer, 0, 1)
    out8 = (out * 255 + 0.5).astype(np.uint8)
    path = os.path.join(OUT, "starfield_tile.png")
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray(out8).save(path)

    o = out8.astype(np.float32)
    seam = np.abs(o[0] - o[-1]).mean()
    inner = np.mean([np.abs(o[j] - o[j + 1]).mean() for j in range(100, N - 100, 97)])
    print(f"starfield: {len(stars)} source stars outside the cluster, {count} stamped, "
          f"tile {N}x{N} -> {rel(path)}")
    print(f"  mean brightness photo {img.mean() * 255:.1f} -> tile {o.mean():.1f}; "
          f"seam row diff {seam:.2f} vs interior row diff {inner:.2f}")

    # 3-tile vertical preview (half scale) and a 1:1 crop across the seam.
    stack = np.vstack([out8] * 3)
    Image.fromarray(stack).resize((N // 2, N * 3 // 2), Image.LANCZOS).save(
        os.path.join(OUT, "starfield_preview_3x.png"))
    crop = stack[N - 256:N + 256, :768].copy()
    margin = np.full((crop.shape[0], 14, 3), 40, np.uint8)
    margin[254:258] = (255, 80, 80)                          # marks the seam row, outside the image
    Image.fromarray(np.hstack([margin, crop])).save(os.path.join(OUT, "starfield_seam_1to1.png"))


if __name__ == "__main__":
    stages = sys.argv[1:] or ["sheets", "starfield", "curated"]
    if "sheets" in stages:
        run_sheets()
    if "starfield" in stages:
        run_starfield()
    if "curated" in stages:
        run_curated()
