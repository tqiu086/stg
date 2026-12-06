"""Tier 1 asset build (CLAUDE.md): extruded + beveled hull from the cutout silhouette, the concept art
projected top-down as base color, and its glow pixels as emissive.

Used by art/blender/build_<id>.py (one thin script per asset). Prerequisite (system Python):
    python tools/make_cutout.py <id>
Reads from art/manifest.yaml: size_m, hull_thickness_m, tri_budget, sockets, muzzle_layout.
muzzle_layout: {spacing: <world_config.csv name>, lanes: [multiples of spacing, left to right],
                edges: true -> two more muzzles at the hull's left and right extremes}
Muzzles sit on the forward-most hull edge of their lane, on the play plane. SOCKET_Core (if listed)
is the origin. Outputs to --out: SM_<id>.fbx, <id>.blend, previews/<id>_{top,34}.png.
"""
import json
import os
import sys

import bpy

import common

BEVEL_FRACTION = 0.15     # bevel width as a fraction of hull thickness
BEVEL_SEGMENTS = 2
SIDE_UV_INSET_M = 0.8     # side faces sample the paint this far inside the edge (the art's edge is dark)


def fit_size(asset, aspect_w_over_l):
    """Largest width x length inside size_m that keeps the art's aspect (never distort the art)."""
    tw, tl = float(asset["size_m"]["width"]), float(asset["size_m"]["length"])
    if aspect_w_over_l * tl <= tw:
        return aspect_w_over_l * tl, tl
    return tw, tw / aspect_w_over_l


def simplify(points, tol):
    """Douglas-Peucker on a closed polygon (meters)."""
    if tol <= 0 or len(points) < 8:
        return points

    def rdp(pts):
        (ax, ay), (bx, by) = pts[0], pts[-1]
        dx, dy = bx - ax, by - ay
        den = (dx * dx + dy * dy) ** 0.5 or 1e-9
        best, idx = 0.0, 0
        for i in range(1, len(pts) - 1):
            d = abs(dy * (pts[i][0] - ax) - dx * (pts[i][1] - ay)) / den
            if d > best:
                best, idx = d, i
        if best <= tol:
            return [pts[0], pts[-1]]
        return rdp(pts[:idx + 1])[:-1] + rdp(pts[idx:])

    # Split the ring at its two farthest-apart points so both halves are open chains.
    far = max(range(len(points)), key=lambda i: (points[i][0] - points[0][0]) ** 2 + (points[i][1] - points[0][1]) ** 2)
    a = rdp(points[:far + 1])
    b = rdp(points[far:] + [points[0]])
    return a[:-1] + b[:-1]


def front_y_at(points, x):
    """Forward-most hull y on the vertical line at lateral position x (polygon edge crossings)."""
    best = None
    n = len(points)
    for i in range(n):
        (xa, ya), (xb, yb) = points[i], points[(i + 1) % n]
        if (xa - x) * (xb - x) <= 0 and xa != xb:
            t = (x - xa) / (xb - xa)
            y = ya + t * (yb - ya)
            best = y if best is None else max(best, y)
    return best


def build_hull(asset_id, points, thickness, holes=()):
    """Extrude the outline; inner loops in `holes` become holes (2D curve fill treats nested loops so)."""
    curve = bpy.data.curves.new("hull_curve", "CURVE")
    curve.dimensions = "2D"
    curve.fill_mode = "BOTH"
    curve.extrude = thickness / 2.0
    for loop in [points, *holes]:
        spline = curve.splines.new("POLY")
        spline.points.add(len(loop) - 1)
        for p, (x, y) in zip(spline.points, loop):
            p.co = (x, y, 0.0, 1.0)
        spline.use_cyclic_u = True
    tmp = common.link(bpy.data.objects.new("hull_tmp", curve))

    bpy.context.view_layer.objects.active = tmp
    tmp.select_set(True)
    bpy.ops.object.convert(target="MESH")
    obj = bpy.context.view_layer.objects.active
    obj.name = f"SM_{asset_id}"
    obj.data.name = f"SM_{asset_id}"

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.remove_doubles(threshold=1e-4)
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")

    bev = obj.modifiers.new("Bevel", "BEVEL")
    bev.width = thickness * BEVEL_FRACTION
    bev.segments = BEVEL_SEGMENTS
    bev.limit_method = "ANGLE"
    bev.harden_normals = False
    bpy.ops.object.modifier_apply(modifier=bev.name)
    return obj


def project_uv_top(obj, width, length):
    """Top-down planar UVs: the hull bbox maps to 0..1, matching the cutout texture."""
    me = obj.data
    while me.uv_layers:  # the curve conversion leaves its own UV layer; keep only ours
        me.uv_layers.remove(me.uv_layers[0])
    uv = me.uv_layers.new(name="UVMap")
    uv.active = True
    uv.active_render = True
    for poly in me.polygons:
        side = abs(poly.normal.z) < 0.5
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            x, y = co.x, co.y
            if side:
                r = (x * x + y * y) ** 0.5
                if r > SIDE_UV_INSET_M:
                    k = (r - SIDE_UV_INSET_M) / r
                    x, y = x * k, y * k
            uv.data[li].uv = (x / width + 0.5, y / length + 0.5)


def add_sockets(asset, obj, points):
    names = [s for s in asset.get("sockets", []) if s != "SOCKET_Core"]   # muzzle-like sockets, in order
    if "SOCKET_Core" in asset.get("sockets", []):
        common.make_socket("SOCKET_Core", (0.0, 0.0, 0.0), obj)
    layout = asset.get("muzzle_layout")
    if not layout:
        return []
    spacing = common.world_config(layout["spacing"])
    spots = []
    for k in layout.get("lanes", []):
        x = k * spacing
        y = front_y_at(points, x)
        if y is None:
            raise SystemExit(f"{asset['id']}: lane x={x:g} m misses the hull outline")
        spots.append((x, y))
    if layout.get("edges"):
        spots.append(min(points, key=lambda p: p[0]))
        spots.append(max(points, key=lambda p: p[0]))
    if len(spots) != len(names):
        raise SystemExit(f"{asset['id']}: muzzle_layout gives {len(spots)} muzzles, sockets list has {len(names)}")
    for name, (x, y) in zip(names, spots):
        common.make_socket(name, (x, y, 0.0), obj)
    return spots


def build(asset_id):
    out_dir = os.path.join(common.ROOT, common.arg_value("--out", "art/export"))
    asset = common.get_asset(asset_id)
    outline_path = os.path.join(common.CUTOUT_DIR, f"{asset_id}_outline.json")
    tex_path = os.path.join(common.CUTOUT_DIR, f"{asset_id}.png")
    emis_path = os.path.join(common.CUTOUT_DIR, f"{asset_id}_emissive.png")
    if not (os.path.isfile(outline_path) and os.path.isfile(tex_path)):
        raise SystemExit(f"missing cutout; run: python tools/make_cutout.py {asset_id}")
    outline = json.load(open(outline_path, encoding="utf-8"))

    width, length = fit_size(asset, outline["aspect_w_over_l"])
    thickness = float(asset["hull_thickness_m"])
    points = [((u - 0.5) * width, (v - 0.5) * length) for u, v in outline["points_uv"]]
    raw_holes = [[((u - 0.5) * width, (v - 0.5) * length) for u, v in loop] for loop in outline.get("holes_uv", [])]

    # Simplify the outline until the hull fits the triangle budget (tolerance grows in steps).
    budget = int(asset.get("tri_budget", 0))
    tol, raw = 0.0, points
    for attempt in range(12):
        common.reset_scene()
        points = simplify(raw, tol)
        holes = [simplify(h, tol) for h in raw_holes]
        holes = [h for h in holes if len(h) >= 3]
        obj = build_hull(asset_id, points, thickness, holes)
        tris = common.mesh_tris(obj)
        if not budget or tris <= budget * 0.95:
            break
        tol = max(0.05, tol * 1.6) if tol else 0.05 * max(width, length) / 40.0
    print(f"OUTLINE {len(raw)} -> {len(points)} points (tolerance {tol:.3f} m), {len(holes)} holes, {tris} tris")
    project_uv_top(obj, width, length)
    emissive = emis_path if outline.get("has_emissive") and os.path.isfile(emis_path) else None
    obj.data.materials.append(common.make_material(f"M_{asset_id}", image_path=tex_path, emission_image_path=emissive))
    for p in obj.data.polygons:
        p.use_smooth = False
    spots = add_sockets(asset, obj, points)

    sys.path.insert(0, os.path.join(common.ROOT, "tools"))
    import validate_asset
    report = validate_asset.validate(obj, asset)
    print(report.text())

    previews = common.render_previews(obj, os.path.join(out_dir, "previews"), asset_id)
    print("PREVIEWS " + " ".join(previews))
    common.save_blend(out_dir, asset_id)
    if not report.ok:
        raise SystemExit("validation failed; not exporting")
    path = common.export_fbx(obj, out_dir, asset_id)
    print(f"EXPORTED {path}")
    print(f"SIZE {width:.2f} x {length:.2f} x {thickness:.2f} m; muzzles " +
          ", ".join(f"({x:.1f}, {y:.1f})" for x, y in spots) + f"; emissive {'yes' if emissive else 'no'}")
