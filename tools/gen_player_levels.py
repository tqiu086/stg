"""Generate spec/data/player_levels.csv from the formulas in GAME_SPEC.md.

Run:  python tools/gen_player_levels.py
The CSV is the source of truth for the game; this script only exists so the
numbers are derived (and checkable) instead of hand-typed.
"""
import csv
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "spec", "data", "player_levels.csv")


def xp_to_next(level: int) -> int:
    if level >= 15:
        return 0
    if level <= 3:
        return 100
    if level <= 6:
        return 250
    if level <= 9:
        return 500
    if level <= 12:
        return 1000
    return 2000  # levels 13-14 (13-15 tier; 15 is max)


def lanes(level: int):
    """(vertical_lanes, side_lanes_per_side) per the spec."""
    if level >= 15:
        return 6, 6
    if level >= 12:
        return 6, 3
    if level >= 9:
        return 4, 2
    if level >= 6:
        return 4, 0
    if level >= 3:
        return 2, 0
    return 1, 0


rows = []
for lv in range(1, 16):
    vert, side = lanes(lv)
    rows.append({
        "Level": lv,
        "Form": (lv - 1) // 3 + 1,
        "XpToNext": xp_to_next(lv),
        "MaxHp": 100 + 50 * (lv - 1),
        "BulletDamage": lv,
        "VerticalLanes": vert,
        "SideLanesPerSide": side,
        "SideAngleDeg": 15 if side else 0,
        "LaserTickDamage": 2 + (lv - 1),
        "LaserWidthM": 5 + (lv - 1),
        "BombDamage": 40 + 10 * (lv - 1),
        "BombCooldownS": 120 - 5 * (lv - 1),
    })

with open(OUT, "w", newline="", encoding="utf-8") as f:
    w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
    w.writeheader()
    w.writerows(rows)

total = sum(r["XpToNext"] for r in rows)
print(f"wrote {OUT}")
print(f"total XP from level 1 to 15: {total}")
