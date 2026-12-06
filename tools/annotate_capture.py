"""Add axis labels and a scale bar to an Unreal capture made by tools/import_to_unreal.py --capture.

Usage: python tools/annotate_capture.py <asset_id> [lit|basecolor] [--bar-m 10]
Reads Saved/StgCaptures/<id>_report.json (uu per pixel, image axes) and world_config.csv
(UnitsPerMeter). Writes Saved/StgCaptures/<id>_<tag>_annotated.png.
"""
import csv
import json
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CAP = os.path.join(ROOT, "Saved", "StgCaptures")


def units_per_meter():
    with open(os.path.join(ROOT, "spec", "data", "world_config.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Name"] == "UnitsPerMeter":
                return float(row["Value"])
    raise KeyError("UnitsPerMeter")


def main():
    args = sys.argv[1:]
    if not args:
        raise SystemExit(__doc__)
    aid = args[0]
    tag = args[1] if len(args) > 1 and not args[1].startswith("--") else "lit"
    bar_m = float(args[args.index("--bar-m") + 1]) if "--bar-m" in args else 10.0

    report = json.load(open(os.path.join(CAP, f"{aid}_report.json"), encoding="utf-8"))
    cap = report["capture"]
    im = Image.open(os.path.join(CAP, f"{aid}_{tag}.png")).convert("RGB")
    d = ImageDraw.Draw(im)
    try:
        font = ImageFont.truetype("arial.ttf", 22)
    except OSError:
        font = ImageFont.load_default()
    W, H = im.size
    fg = (255, 220, 80)

    # Axis gizmo, bottom-left.
    ox, oy, L = 60, H - 60, 70
    d.line([(ox, oy), (ox, oy - L)], fill=(255, 80, 80), width=4)
    d.text((ox - 10, oy - L - 30), f"{cap['image_up']} (up the screen)", fill=(255, 80, 80), font=font)
    d.line([(ox, oy), (ox + L, oy)], fill=(80, 255, 120), width=4)
    d.text((ox + L + 8, oy - 12), cap["image_right"], fill=(80, 255, 120), font=font)

    # Scale bar, bottom-right.
    bar_px = bar_m * units_per_meter() / cap["uu_per_pixel"]
    x1, y = W - 40, H - 50
    x0 = x1 - bar_px
    d.line([(x0, y), (x1, y)], fill=fg, width=4)
    d.line([(x0, y - 8), (x0, y + 8)], fill=fg, width=3)
    d.line([(x1, y - 8), (x1, y + 8)], fill=fg, width=3)
    d.text((x0, y - 34), f"{bar_m:g} m = {bar_m * units_per_meter():g} uu", fill=fg, font=font)

    status = "PASS" if report["ok"] else "FAIL"
    d.text((20, 16), f"{aid}  |  orthographic top-down  |  checks: {status}", fill=fg, font=font)
    y_txt = 46
    for name, loc in sorted(report["sockets"].items()):
        d.text((20, y_txt), f"{name}: ({loc[0]:g}, {loc[1]:g}, {loc[2]:g}) uu", fill=(200, 200, 200), font=font)
        y_txt += 26

    out = os.path.join(CAP, f"{aid}_{tag}_annotated.png")
    im.save(out)
    print(out)


main()
