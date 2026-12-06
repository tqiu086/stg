"""Low-poly bullet meshes: a sphere or a capsule exactly the collision size from bullets.csv.

Used by art/blender/build_bullet_<kind>.py. Reads from art/manifest.yaml: size_m (width = diameter,
length = total length along the flight direction, Blender +Y = Unreal +X), shape (sphere | capsule),
tri_budget. The cross-section is round (height = width). A UV sphere with an odd ring count has no
equator ring; moving its two halves apart along Y turns the middle band into the capsule's cylinder.
Outputs to --out: SM_<id>.fbx, <id>.blend, previews/<id>_{top,34}.png.
"""
import os
import sys

import bmesh
import bpy
import mathutils

import common

SEGMENTS = 8


def build(asset_id):
    out_dir = os.path.join(common.ROOT, common.arg_value("--out", "art/export"))
    asset = common.get_asset(asset_id)
    width, length = float(asset["size_m"]["width"]), float(asset["size_m"]["length"])
    capsule = asset.get("shape") == "capsule" and length > width
    common.reset_scene()

    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=SEGMENTS, v_segments=5 if capsule else 6, radius=width * 0.5)
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=mathutils.Matrix.Rotation(1.5707963, 3, "X"))  # poles on +-Y
    if capsule:
        # Without an equator ring the widest ring is a little smaller than the radius: scale the
        # cross-section back up so the capsule is exactly as wide as its collision shape.
        widest = max((v.co.x ** 2 + v.co.z ** 2) ** 0.5 for v in bm.verts)
        half = (length - width) * 0.5
        for v in bm.verts:
            v.co.x *= width * 0.5 / widest
            v.co.z *= width * 0.5 / widest
            v.co.y += half if v.co.y > 0 else -half
    me = bpy.data.meshes.new(f"SM_{asset_id}")
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new(f"SM_{asset_id}", me)
    common.link(obj)
    for p in me.polygons:
        p.use_smooth = True
    me.materials.append(common.make_material(f"M_{asset_id}", color=(1.0, 1.0, 1.0, 1.0)))
    print(f"SHAPE {'capsule' if capsule else 'sphere'} {width:g} x {length:g} m, {common.mesh_tris(obj)} tris")

    sys.path.insert(0, os.path.join(common.ROOT, "tools"))
    import validate_asset
    report = validate_asset.validate(obj, asset)
    print(report.text())
    common.render_previews(obj, os.path.join(out_dir, "previews"), asset_id)
    common.save_blend(out_dir, asset_id)
    if not report.ok:
        raise SystemExit("validation failed; not exporting")
    print(f"EXPORTED {common.export_fbx(obj, out_dir, asset_id)}")
