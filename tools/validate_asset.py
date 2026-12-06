"""Validate a built asset against art/manifest.yaml. Runs inside Blender.

From a build script:   import validate_asset; report = validate_asset.validate(obj, asset)
Standalone on a .blend: "D:\\blender\\blender.exe" --background art/export/<id>.blend
                          --python tools/validate_asset.py -- --id <id>

Checks: naming (SM_/M_/SOCKET_), applied transforms, origin at world origin and centered in XY,
dimensions vs size_m (aspect-preserving fit: no axis over, the tighter axis within tolerance),
triangle budget, required sockets present (SOCKET_Core exactly at the origin).
"""
import os
import sys

import bpy

DIM_TOLERANCE = 0.02      # 2 % of the manifest size
CENTER_TOLERANCE_M = 0.05      # at least this, or CENTER_TOLERANCE_FRACTION of the asset size
CENTER_TOLERANCE_FRACTION = 0.003


class Report:
    def __init__(self, asset_id):
        self.asset_id = asset_id
        self.lines = []
        self.ok = True

    def check(self, cond, label, detail=""):
        self.lines.append(f"  [{'PASS' if cond else 'FAIL'}] {label}{(': ' + detail) if detail else ''}")
        self.ok &= bool(cond)

    def text(self):
        head = f"VALIDATE {self.asset_id}: {'OK' if self.ok else 'FAILED'}"
        return "\n".join([head] + self.lines)


def _tris(obj):
    dg = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(dg)
    me = ev.to_mesh()
    n = sum(len(p.vertices) - 2 for p in me.polygons)
    ev.to_mesh_clear()
    return n


def _bounds(obj):
    xs, ys, zs = zip(*[(obj.matrix_world @ v.co)[:] for v in obj.data.vertices])
    return (min(xs), max(xs)), (min(ys), max(ys)), (min(zs), max(zs))


def validate(obj, asset):
    aid = asset["id"]
    r = Report(aid)

    r.check(obj.type == "MESH", "object is a mesh", obj.type)
    r.check(obj.name == f"SM_{aid}", "object name", obj.name)
    r.check(obj.data.name == f"SM_{aid}", "mesh data name", obj.data.name)

    r.check(tuple(round(v, 6) for v in obj.location) == (0, 0, 0), "origin at world origin", str(tuple(obj.location)))
    r.check(tuple(round(v, 6) for v in obj.rotation_euler) == (0, 0, 0), "rotation applied", str(tuple(obj.rotation_euler)))
    r.check(tuple(round(v, 6) for v in obj.scale) == (1, 1, 1), "scale applied", str(tuple(obj.scale)))
    r.check(bpy.context.scene.unit_settings.scale_length == 1.0, "scene unit scale 1.0")

    (x0, x1), (y0, y1), (z0, z1) = _bounds(obj)
    w, l = x1 - x0, y1 - y0
    tw, tl = float(asset["size_m"]["width"]), float(asset["size_m"]["length"])
    fit = max(w / tw, l / tl)
    r.check(w <= tw * (1 + DIM_TOLERANCE) and l <= tl * (1 + DIM_TOLERANCE),
            "fits size_m", f"{w:.2f} x {l:.2f} m (manifest {tw:g} x {tl:g}, X = width, Y = length)")
    r.check(fit >= 1 - DIM_TOLERANCE, "fills size_m on its tighter axis", f"{fit * 100:.1f}%")
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    tol = max(CENTER_TOLERANCE_M, CENTER_TOLERANCE_FRACTION * max(tw, tl))
    r.check(abs(cx) <= tol and abs(cy) <= tol,
            "origin centered in XY", f"bbox center ({cx:.3f}, {cy:.3f}), tolerance {tol:.2f} m")

    tris = _tris(obj)
    budget = int(asset.get("tri_budget", 0))
    r.check(tris <= budget, "triangle budget", f"{tris} / {budget}")

    for slot in obj.material_slots:
        if slot.material:
            r.check(slot.material.name.startswith("M_"), "material name", slot.material.name)

    children = {c.name: c for c in obj.children}
    for c in children.values():
        r.check(c.type == "EMPTY" and c.name.startswith("SOCKET_"), "child is a SOCKET_ empty", c.name)
    for s in asset.get("sockets", []):
        r.check(s in children, "socket present", s)
    if "SOCKET_Core" in children:
        loc = children["SOCKET_Core"].location
        r.check(loc.length < 1e-6, "SOCKET_Core at the mesh origin", str(tuple(loc)))
    return r


def _main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--id" not in argv:
        print("usage: ... --python tools/validate_asset.py -- --id <asset_id>")
        raise SystemExit(2)
    aid = argv[argv.index("--id") + 1]
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "art", "blender", "lib"))
    import common
    obj = bpy.data.objects.get(f"SM_{aid}")
    if obj is None:
        print(f"VALIDATE {aid}: FAILED\n  [FAIL] object SM_{aid} not found")
        raise SystemExit(1)
    report = validate(obj, common.get_asset(aid))
    print(report.text())
    raise SystemExit(0 if report.ok else 1)


if __name__ == "__main__":
    _main()
