"""FBX axis/scale test: an arrow pointing along ship-forward (+Y in Blender).

Run:
  "D:\\blender\\blender.exe" --background --python art/blender/axis_test.py -- --out art/export
Then import with tools/import_to_unreal.py (--id axis_test). In Unreal the sockets must read:
  Tip   = (+L/2*100, 0, 0)   nose along +X, 1 m = 100 uu
  Right = (0, +W/2*100, 0)   Blender +X (ship right) -> Unreal +Y (screen right)
  Top   = (0, 0, +H*100)     Blender +Z -> Unreal +Z
Any sign or axis swap there means FBX_EXPORT_SETTINGS in lib/common.py is wrong.
"""
import os
import sys

import bmesh
import bpy
import mathutils

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))
import common  # noqa: E402

ASSET_ID = "axis_test"


def add_box(bm, x0, x1, y0, y1, z0, z1):
    geom = bmesh.ops.create_cube(bm, size=1.0)["verts"]
    s = mathutils.Matrix.Diagonal((x1 - x0, y1 - y0, z1 - z0, 1.0))
    t = mathutils.Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    bmesh.ops.transform(bm, matrix=t @ s, verts=geom)


def add_head(bm, half_w, y0, y1, z0, z1):
    """Triangular prism: base at y0 spanning +/-half_w, tip at y1 (on the center line)."""
    pts = [(-half_w, y0), (half_w, y0), (0.0, y1)]
    bottom = [bm.verts.new((x, y, z0)) for x, y in pts]
    top = [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(list(reversed(bottom)))
    bm.faces.new(top)
    for i in range(3):
        j = (i + 1) % 3
        bm.faces.new((bottom[i], bottom[j], top[j], top[i]))


def main():
    out_dir = os.path.join(common.ROOT, common.arg_value("--out", "art/export"))
    asset = common.get_asset(ASSET_ID)
    L = float(asset["size_m"]["length"])
    W = float(asset["size_m"]["width"])
    H = W * 0.25          # slab thickness
    shaft = W * 0.3
    head_len = L * 0.3

    common.reset_scene()
    bm = bmesh.new()
    # Shaft from tail to head base, head to the tip at +L/2.
    add_box(bm, -shaft / 2, shaft / 2, -L / 2, L / 2 - head_len, -H / 2, H / 2)
    add_head(bm, W / 2, L / 2 - head_len, L / 2, -H / 2, H / 2)
    # Right marker (+X side, near the tail) and top fin (+Z, near the tail).
    add_box(bm, shaft / 2, W / 2, -L / 2, -L / 2 + L * 0.15, -H / 2, H / 2)
    add_box(bm, -shaft * 0.15, shaft * 0.15, -L / 2, -L / 2 + L * 0.25, H / 2, H / 2 + W * 0.5)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    me = bpy.data.meshes.new(f"SM_{ASSET_ID}")
    bm.to_mesh(me)
    bm.free()
    obj = common.link(bpy.data.objects.new(f"SM_{ASSET_ID}", me))
    obj.data.materials.append(common.make_material("M_axis_test", (0.9, 0.2, 0.1, 1.0)))

    common.make_socket("SOCKET_Tip", (0, L / 2, 0), obj)
    common.make_socket("SOCKET_Right", (W / 2, 0, 0), obj)
    common.make_socket("SOCKET_Top", (0, 0, H / 2 + W * 0.5), obj)

    sys.path.insert(0, os.path.join(common.ROOT, "tools"))
    import validate_asset
    report = validate_asset.validate(obj, asset)
    print(report.text())
    if not report.ok:
        raise SystemExit(1)

    common.save_blend(out_dir, ASSET_ID)
    path = common.export_fbx(obj, out_dir, ASSET_ID)
    print(f"EXPORTED {path}")
    print(f"EXPECT Tip=({L / 2 * 100:g},0,0) Right=(0,{W / 2 * 100:g},0) Top=(0,0,{(H / 2 + W * 0.5) * 100:g}) uu")


main()
