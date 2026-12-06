"""Build bullet_enemy_round (low-poly bullet). See art/blender/lib/primitive.py.

Run:  "D:\blender\blender.exe" --background --python art/blender/build_bullet_enemy_round.py -- --out art/export
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))
import primitive  # noqa: E402

primitive.build("bullet_enemy_round")
