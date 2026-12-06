"""Build enemy_medium (Tier 1). See art/blender/lib/tier1.py.

Prerequisite (system Python):  python tools/make_cutout.py enemy_medium
Run:  "D:\blender\blender.exe" --background --python art/blender/build_enemy_medium.py -- --out art/export
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))
import tier1  # noqa: E402

tier1.build("enemy_medium")
