"""Build boss_shotgun from the user's 3D model. See art/blender/lib/imported.py.

Run:  "D:\blender\blender.exe" --background --python art/blender/build_boss_shotgun.py -- --out art/export
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))
import imported  # noqa: E402

imported.build("boss_shotgun")
