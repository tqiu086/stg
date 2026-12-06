"""Shared helpers for art/blender/build_<id>.py scripts (run inside Blender).

Conventions (see CLAUDE.md):
- 1 Blender unit = 1 m, scene unit scale 1.0.
- Ship nose points +Y, top faces +Z, origin = ship center (the core).
- Sockets are empties named SOCKET_<Name>, parented to the mesh.

FBX axis settings live here (FBX_EXPORT_SETTINGS) and were verified with
art/blender/axis_test.py + tools/import_to_unreal.py. Re-run that test if they change.
"""
import csv
import json
import math
import os
import subprocess
import sys

import bpy
import mathutils

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
MANIFEST = os.path.join(ROOT, "art", "manifest.yaml")
EXPORT_DIR = os.path.join(ROOT, "art", "export")
CUTOUT_DIR = os.path.join(ROOT, "art", "refs", "cutouts")
SPEC_DATA = os.path.join(ROOT, "spec", "data")

# Axis test (2026-11-18, UE 5.8 legacy FBX importer, convert_scene on): the importer converts the FBX
# axis system back to Unreal's, so axis_forward/axis_up here do NOT change the result (tested -Z, X, -X).
# The orientation fix is the import rotation in tools/import_to_unreal.py (yaw +90), which gives:
#   Blender +Y (nose) -> Unreal +X, Blender +X (right) -> Unreal +Y, Blender +Z -> Unreal +Z, 1 m = 100 uu.
# Re-run art/blender/axis_test.py and tools/import_to_unreal.py --id axis_test --capture after any change.
FBX_EXPORT_SETTINGS = dict(
    axis_forward="-Z",
    axis_up="Y",
    apply_unit_scale=True,
    apply_scale_options="FBX_SCALE_NONE",
    global_scale=1.0,
    bake_space_transform=False,
    object_types={"MESH", "EMPTY"},
    use_mesh_modifiers=True,
    mesh_smooth_type="FACE",
    add_leaf_bones=False,
    use_custom_props=False,
    path_mode="STRIP",
    embed_textures=False,
)

# ---------------------------------------------------------------- args / data
def script_args():
    """Arguments after the '--' separator on the Blender command line."""
    argv = sys.argv
    return argv[argv.index("--") + 1:] if "--" in argv else []


def arg_value(name, default=None):
    args = script_args()
    if name in args:
        i = args.index(name)
        if i + 1 < len(args):
            return args[i + 1]
    return default


def load_manifest():
    try:
        import yaml  # noqa: F401
        with open(MANIFEST, encoding="utf-8") as f:
            return yaml.safe_load(f)
    except ImportError:
        # Blender's Python ships without PyYAML; ask the system Python (which has it) for JSON.
        py = os.environ.get("STG_PYTHON", "python")
        code = ("import json,sys,yaml;"
                "json.dump(yaml.safe_load(open(sys.argv[1],encoding='utf-8')),sys.stdout)")
        try:
            out = subprocess.run([py, "-c", code, MANIFEST], capture_output=True, text=True, check=True)
        except (OSError, subprocess.CalledProcessError) as e:
            raise RuntimeError(
                f"Cannot read {MANIFEST}: Blender has no PyYAML and '{py}' failed ({e}). "
                "Set STG_PYTHON to a Python that has PyYAML.") from e
        return json.loads(out.stdout)


def resolve_size(asset, spec_data_dir):
    """size_m may be {width, length} or {csv: <table>, row: <first-column value>} -> that row's Size_m
    as both width and length (or width_column / length_column for separate columns), so art follows the gameplay size in spec/data (CLAUDE.md: no duplicate numbers)."""
    import csv as _csv
    size = asset.get("size_m") or {}
    if "csv" in size:
        with open(os.path.join(spec_data_dir, f"{size['csv']}.csv"), encoding="utf-8") as f:
            reader = _csv.reader(f)
            header = next(reader)
            wcol = header.index(size.get("width_column", size.get("column", "Size_m")))
            lcol = header.index(size.get("length_column", size.get("column", "Size_m")))
            for row in reader:
                if row[0] == size["row"]:
                    asset["size_m"] = {"width": float(row[wcol]), "length": float(row[lcol]),
                                       "from": f"{size['csv']}.csv:{size['row']}"}
                    break
            else:
                raise KeyError(f"{size['row']} not in {size['csv']}.csv")
    return asset


def get_asset(asset_id):
    """Manifest entry for asset_id with the manifest defaults merged in."""
    m = load_manifest()
    defaults = m.get("defaults", {})
    for key, group in m.items():
        if key == "defaults" or not isinstance(group, list):
            continue
        for entry in group:
            if entry.get("id") == asset_id:
                merged = dict(defaults)
                merged.update(entry)
                merged["category"] = key
                return resolve_size(merged, SPEC_DATA)
    raise KeyError(f"{asset_id} not found in {MANIFEST}")


def world_config(name):
    """A Value from spec/data/world_config.csv (source of truth for gameplay numbers)."""
    with open(os.path.join(SPEC_DATA, "world_config.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Name"] == name:
                return float(row["Value"])
    raise KeyError(f"{name} not in world_config.csv")


# ---------------------------------------------------------------- scene
def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.unit_settings.system = "METRIC"
    s.unit_settings.scale_length = 1.0
    s.unit_settings.length_unit = "METERS"
    return s


def make_socket(name, location, parent, size=1.0):
    assert name.startswith("SOCKET_"), name
    e = bpy.data.objects.new(name, None)
    e.empty_display_type = "ARROWS"
    e.empty_display_size = size
    bpy.context.scene.collection.objects.link(e)
    e.parent = parent
    e.location = location
    return e


def link(obj):
    bpy.context.scene.collection.objects.link(obj)
    return obj


def make_material(name, color=(0.8, 0.8, 0.8, 1.0), image_path=None, emission=None, emission_image_path=None,
                  emission_strength=2.0):
    """Principled material. Nodes are found by type, never by (localized) name."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Roughness"].default_value = 0.45
    if image_path:
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(image_path, check_existing=True)
        tex.interpolation = "Linear"
        tex.extension = "EXTEND"
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if emission:
        bsdf.inputs["Emission Color"].default_value = emission
        bsdf.inputs["Emission Strength"].default_value = 1.0
    if emission_image_path:
        etex = nt.nodes.new("ShaderNodeTexImage")
        etex.image = bpy.data.images.load(emission_image_path, check_existing=True)
        etex.extension = "EXTEND"
        nt.links.new(etex.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = emission_strength
    return mat


def mesh_tris(obj):
    """Triangle count after modifiers."""
    dg = bpy.context.evaluated_depsgraph_get()
    me = obj.evaluated_get(dg).to_mesh()
    n = sum(len(p.vertices) - 2 for p in me.polygons)
    obj.evaluated_get(dg).to_mesh_clear()
    return n


# ---------------------------------------------------------------- export
def export_fbx(mesh_obj, out_dir, asset_id):
    """Export the mesh and its SOCKET_ children as SM_<id>.fbx. Returns the path."""
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, f"SM_{asset_id}.fbx")
    bpy.ops.object.select_all(action="DESELECT")
    mesh_obj.select_set(True)
    for c in mesh_obj.children:
        c.select_set(True)
    bpy.context.view_layer.objects.active = mesh_obj
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, **FBX_EXPORT_SETTINGS)
    return path


def save_blend(out_dir, asset_id):
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, f"{asset_id}.blend")
    bpy.ops.wm.save_as_mainfile(filepath=path, check_existing=False)
    return path


# ---------------------------------------------------------------- previews
def _set_engine(scene, preferred):
    for eng in preferred:
        try:
            scene.render.engine = eng
            return eng
        except TypeError:
            continue
    return scene.render.engine


def render_previews(target, out_dir, asset_id, resolution=768):
    """Render <id>_top.png (orthographic, nose up) and <id>_34.png (3/4 view). Returns paths."""
    scene = bpy.context.scene
    _set_engine(scene, ["BLENDER_EEVEE_NEXT", "BLENDER_EEVEE", "BLENDER_WORKBENCH"])
    scene.render.resolution_x = resolution
    scene.render.resolution_y = resolution
    scene.render.film_transparent = False
    scene.render.image_settings.file_format = "PNG"
    try:
        scene.view_settings.view_transform = "Standard"
    except TypeError:
        pass

    world = bpy.data.worlds.new("PreviewWorld")
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs["Color"].default_value = (0.02, 0.02, 0.025, 1.0)
    bg.inputs["Strength"].default_value = 1.0
    scene.world = world

    sun_data = bpy.data.lights.new("PreviewSun", "SUN")
    sun_data.energy = 3.0
    sun = link(bpy.data.objects.new("PreviewSun", sun_data))
    sun.rotation_euler = (math.radians(25), math.radians(-15), math.radians(20))
    fill_data = bpy.data.lights.new("PreviewFill", "SUN")
    fill_data.energy = 1.0
    fill = link(bpy.data.objects.new("PreviewFill", fill_data))
    fill.rotation_euler = (math.radians(-60), math.radians(30), 0)

    dims = target.dimensions
    extent = max(dims.x, dims.y) * 1.15

    cam_data = bpy.data.cameras.new("PreviewCam")
    cam = link(bpy.data.objects.new("PreviewCam", cam_data))
    scene.camera = cam
    paths = []

    # Top: looking down -Z, Blender +Y (nose) up in the image, +X right.
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = extent
    cam.location = (0, 0, 100)
    cam.rotation_euler = (0, 0, 0)
    cam_data.clip_end = 1000
    scene.render.filepath = os.path.join(out_dir, f"{asset_id}_top.png")
    bpy.ops.render.render(write_still=True)
    paths.append(scene.render.filepath)

    # 3/4: from front-right-above, perspective.
    cam_data.type = "PERSP"
    cam_data.lens = 50
    d = extent * 1.1
    loc = mathutils.Vector((d * 0.55, d * 0.75, d * 0.6))
    cam.location = loc
    cam.rotation_euler = (-loc).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = os.path.join(out_dir, f"{asset_id}_34.png")
    bpy.ops.render.render(write_still=True)
    paths.append(scene.render.filepath)

    for o in (sun, fill, cam):
        bpy.data.objects.remove(o)
    return paths
