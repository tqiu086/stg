"""Build an asset from a ready-made 3D model (the user's own, made in another tool) instead of a cutout.

Used by art/blender/build_<id>.py. Reads from art/manifest.yaml: model_ref (source .blend), source_nose
(+X, -X, +Y or -Y: where the model's nose points), size_m, hull_thickness_m, hull_top_m, tri_budget,
sockets, emissive {hue, sat_min, value_min}.

Steps:
  1. Open model_ref without running its scripts; join its meshes; keep only the largest connected
     part (generators leave debris outside the body: labels, effects). Removed parts are reported.
  2. Turn the nose to +Y (project convention), fit width x length into size_m without distortion,
     compress the height to hull_thickness_m with the top at hull_top_m, center XY on the origin.
  3. Decimate (collapse, UVs kept) to 95% of tri_budget; smooth shading.
  4. Write the base color as art/export/textures/<id>_basecolor.png and an emissive mask (pixels of
     the emissive hue/saturation/value, black elsewhere) as <id>_emissive.png; the Unreal importer
     uses them in MI_<id>.
  5. Sockets where StgEnemy.cpp fires from: EdgeMuzzle(L) = the point at lateral L on the front of the
     Size_m/2 circle. Fan/aimed/random muzzles at L = 0; machine-gun rows at -R/2 + offsets (left)
     and +R/2 + offsets (right), offsets = (k - (Rows-1)/2) * RowSpacing_m from bosses.csv.
  6. Validate, render previews, save .blend, export FBX (same as Tier 1).
"""
import csv
import math
import os
import sys

import bmesh
import bpy
import mathutils
import numpy as np

import common

NOSE_TO_Y_DEG = {"+Y": 0.0, "+X": 90.0, "-Y": 180.0, "-X": -90.0}


def keep_largest_part(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    seen, parts = set(), []
    for v in bm.verts:
        if v.index in seen:
            continue
        stack, comp = [v], []
        seen.add(v.index)
        while stack:
            x = stack.pop()
            comp.append(x)
            for e in x.link_edges:
                y = e.other_vert(x)
                if y.index not in seen:
                    seen.add(y.index)
                    stack.append(y)
        parts.append(comp)
    parts.sort(key=len, reverse=True)
    removed = []
    for comp in parts[1:]:
        co = [v.co for v in comp]
        removed.append((len(comp), tuple(round(min(c[i] for c in co), 2) for i in range(3)),
                        tuple(round(max(c[i] for c in co), 2) for i in range(3))))
        bmesh.ops.delete(bm, geom=comp, context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    return len(parts), removed


def boss_row(asset_id):
    with open(os.path.join(common.SPEC_DATA, "bosses.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Id"] == asset_id:
                return row
    raise KeyError(asset_id)


def edge_muzzle(radius, lateral):
    """StgEnemy::EdgeMuzzle in Blender coordinates (nose +Y, right +X)."""
    lat = max(-radius, min(radius, lateral))
    return (lat, math.sqrt(max(0.0, radius * radius - lat * lat)), 0.0)


def socket_spots(asset):
    row = boss_row(asset["id"])
    radius = float(row["Size_m"]) * 0.5
    spots = {}
    rows = int(row["Rows"] or 0)
    for k in range(rows):
        off = (k - (rows - 1) * 0.5) * float(row["RowSpacing_m"])
        spots[f"SOCKET_Left_Row_{k + 1:02d}"] = edge_muzzle(radius, -radius * 0.5 + off)
        spots[f"SOCKET_Right_Row_{k + 1:02d}"] = edge_muzzle(radius, radius * 0.5 + off)
    for name in ("SOCKET_FanMuzzle", "SOCKET_AimedMuzzle", "SOCKET_RandomRoundMuzzle"):
        spots[name] = edge_muzzle(radius, 0.0)
    missing = [s for s in asset.get("sockets", []) if s not in spots]
    if missing:
        raise SystemExit(f"{asset['id']}: no rule for sockets {missing}")
    return [(s, spots[s]) for s in asset.get("sockets", [])]


def find_images(mat):
    """Base color and normal images of a Principled material (found by links, not names)."""
    base = normal = None
    for link in mat.node_tree.links:
        n = link.from_node
        if n.type != "TEX_IMAGE" or not n.image:
            continue
        to = link.to_node
        if to.type == "BSDF_PRINCIPLED" and link.to_socket.identifier == "Base Color":
            base = n.image
        elif to.type == "NORMAL_MAP":
            normal = n.image
    return base, normal


def save_image(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    out = bpy.data.images.new(os.path.basename(path), w, h, alpha=True)
    out.pixels.foreach_set(px)
    out.filepath_raw = path
    out.file_format = "PNG"
    out.save()
    return px.reshape(h, w, 4)


def write_emissive(rgba, spec, path):
    rgb = rgba[..., :3]
    mx, mn = rgb.max(-1), rgb.min(-1)
    sat = np.where(mx > 1e-6, (mx - mn) / np.maximum(mx, 1e-6), 0.0)
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    d = np.maximum(mx - mn, 1e-6)
    hue = np.where(mx == r, ((g - b) / d) % 6.0, np.where(mx == g, (b - r) / d + 2.0, (r - g) / d + 4.0)) / 6.0
    in_hue = np.zeros(hue.shape, bool)
    for lo, hi in spec["hue"]:
        in_hue |= (hue >= lo) & (hue <= hi)
    mask = in_hue & (sat >= spec["sat_min"]) & (mx >= spec["value_min"])
    out = np.zeros_like(rgba)
    out[..., :3] = rgb * mask[..., None]
    out[..., 3] = 1.0
    h, w = mask.shape
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=True)
    img.pixels.foreach_set(out.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    return float(mask.mean())


def build(asset_id):
    out_dir = os.path.join(common.ROOT, common.arg_value("--out", "art/export"))
    asset = common.get_asset(asset_id)
    src = os.path.join(common.ROOT, asset["model_ref"])
    bpy.ops.wm.open_mainfile(filepath=src, load_ui=False, use_scripts=False)

    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    for o in list(bpy.data.objects):
        if o.type != "MESH":
            bpy.data.objects.remove(o)
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    n_parts, removed = keep_largest_part(obj)
    print(f"PARTS {n_parts}: kept the main hull, removed {len(removed)}")
    for verts, lo, hi in removed:
        print(f"  removed {verts} verts, bbox {lo}..{hi}")

    # Nose to +Y, then fit size and height, center XY.
    me = obj.data
    me.transform(mathutils.Matrix.Rotation(math.radians(NOSE_TO_Y_DEG[asset["source_nose"]]), 4, "Z"))
    co = np.empty(len(me.vertices) * 3, dtype=np.float64)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    lo, hi = co.min(0), co.max(0)
    ext = hi - lo
    tw, tl = float(asset["size_m"]["width"]), float(asset["size_m"]["length"])
    s = min(tw / ext[0], tl / ext[1])
    sz = float(asset["hull_thickness_m"]) / ext[2]
    center = (lo + hi) * 0.5
    co = (co - [center[0], center[1], hi[2]]) * [s, s, sz] + [0.0, 0.0, float(asset["hull_top_m"])]
    me.vertices.foreach_set("co", co.ravel())
    me.update()
    print(f"FIT xy scale {s:.2f}, z scale {sz:.2f}: {ext[0] * s:.1f} x {ext[1] * s:.1f} x {ext[2] * sz:.1f} m")

    # Decimate to the budget.
    budget = int(asset.get("tri_budget", 0))
    tris = common.mesh_tris(obj)
    if budget and tris > budget * 0.95:
        mod = obj.modifiers.new("Decimate", "DECIMATE")
        mod.decimate_type = "COLLAPSE"
        mod.ratio = budget * 0.95 / tris
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)
    print(f"TRIS {tris} -> {common.mesh_tris(obj)} (budget {budget})")
    if me.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    bpy.ops.object.shade_smooth()

    # Names, textures, emissive mask.
    obj.name = f"SM_{asset_id}"
    me.name = f"SM_{asset_id}"
    mat = obj.material_slots[0].material
    mat.name = f"M_{asset_id}"
    base, _ = find_images(mat)
    if base is None:
        raise SystemExit(f"{asset_id}: no base color image in the source material")
    tex_dir = os.path.join(out_dir, "textures")
    rgba = save_image(base, os.path.join(tex_dir, f"{asset_id}_basecolor.png"))
    if asset.get("emissive"):
        frac = write_emissive(rgba, asset["emissive"], os.path.join(tex_dir, f"{asset_id}_emissive.png"))
        print(f"EMISSIVE {frac * 100:.2f}% of the texture glows")

    for name, loc in socket_spots(asset):
        common.make_socket(name, loc, obj, size=5.0)

    sys.path.insert(0, os.path.join(common.ROOT, "tools"))
    import validate_asset
    report = validate_asset.validate(obj, asset)
    print(report.text())
    previews = common.render_previews(obj, os.path.join(out_dir, "previews"), asset_id)
    print("PREVIEWS " + " ".join(previews))
    common.save_blend(out_dir, asset_id)
    if not report.ok:
        raise SystemExit("validation failed; not exporting")
    print(f"EXPORTED {common.export_fbx(obj, out_dir, asset_id)}")
