"""Import art/export/SM_<id>.fbx into Unreal and (optionally) capture an orthographic top-down image.

Runs inside the Unreal Editor's Python:
  UnrealEditor-Cmd.exe stg.uproject -ExecutePythonScript="tools/import_to_unreal.py --id player_form_1"
  UnrealEditor-Cmd.exe stg.uproject -ExecutePythonScript="tools/import_to_unreal.py --id player_form_1 --capture-only"
      -unattended -RenderOffscreen -nosplash -nosound -stdout
  UnrealEditor-Cmd.exe stg.uproject -ExecutePythonScript="tools/import_to_unreal.py --audio"
      imports every audio/export/SW_<id>.wav listed under `audio:` in art/manifest.yaml into
      /Game/Audio/SW_<id> (music entries with loop: true are set to loop), then quits.
(or set STG_IMPORT_ARGS="--id ... --capture" if your launcher drops script arguments)

What it does:
  1. Imports the FBX with the legacy FBX importer (fixed settings below, no axis/scale conversion
     beyond the FBX's own, sockets from SOCKET_ empties).
  2. Renames sockets back to their Blender names (the importer strips "SOCKET_"; CLAUDE.md names
     sockets SOCKET_Core, SOCKET_Muzzle_01, ...).
  3. If art/refs/cutouts/<id>.png exists: imports it as T_<id>, makes MI_<id> from M_StgTier1.
  4. Checks bounds against manifest size_m x UnitsPerMeter (world_config.csv) and prints sockets.
  5. --capture: renders the mesh from straight above with an orthographic SceneCapture
     (screen up = +X, screen right = +Y) to Saved/StgCaptures/<id>_*.png, then quits.
Results go to stdout as lines starting with "STG:" and to Saved/StgCaptures/<id>_report.json.
"""
import csv
import json
import os
import shlex
import subprocess
import sys

import unreal

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
EXPORT_DIR = os.path.join(ROOT, "art", "export")
CUTOUT_DIR = os.path.join(ROOT, "art", "refs", "cutouts")
CAPTURE_DIR = os.path.join(ROOT, "Saved", "StgCaptures")
MASTER_MATERIAL = "/Game/Art/Materials/M_StgTier1"
PREVIEW_LEVEL = "/Game/Dev/L_AssetPreview"
DIM_TOLERANCE = 0.02


def log(msg):
    unreal.log(f"STG: {msg}")


# ---------------------------------------------------------------- args / data
def parse_args():
    argv = sys.argv[1:]
    if not argv and os.environ.get("STG_IMPORT_ARGS"):
        argv = shlex.split(os.environ["STG_IMPORT_ARGS"])
    args = {"id": None, "capture": False, "quit": True, "capture_only": False, "audio": False}
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--id":
            args["id"] = argv[i + 1]
            i += 1
        elif a == "--capture":
            args["capture"] = True
        elif a == "--audio":
            args["audio"] = True
        elif a == "--no-quit":
            args["quit"] = False
        elif a == "--capture-only":
            # Skip the import; capture the existing asset. Use after an import so freshly imported
            # textures have finished compiling (an in-run capture can show them untextured).
            args["capture"] = True
            args["capture_only"] = True
        i += 1
    if not args["id"] and not args["audio"]:
        raise SystemExit("usage: import_to_unreal.py --id <asset_id> [--capture] [--no-quit]  |  --audio")
    return args


def load_manifest():
    path = os.path.join(ROOT, "art", "manifest.yaml")
    try:
        import yaml
        with open(path, encoding="utf-8") as f:
            return yaml.safe_load(f)
    except ImportError:
        py = os.environ.get("STG_PYTHON", "python")
        code = "import json,sys,yaml;json.dump(yaml.safe_load(open(sys.argv[1],encoding='utf-8')),sys.stdout)"
        out = subprocess.run([py, "-c", code, path], capture_output=True, text=True, check=True)
        return json.loads(out.stdout)


def resolve_size(asset, spec_data_dir):
    """size_m may be {width, length} or {csv: <table>, row: <first-column value>} -> that row's Size_m
    as both width and length, so art follows the gameplay size in spec/data (CLAUDE.md: no duplicate numbers)."""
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
    m = load_manifest()
    for key, group in m.items():
        if key == "defaults" or not isinstance(group, list):
            continue
        for entry in group:
            if entry.get("id") == asset_id:
                merged = dict(m.get("defaults", {}))
                merged.update(entry)
                merged["category"] = key
                return resolve_size(merged, os.path.join(ROOT, "spec", "data"))
    raise KeyError(asset_id)


def world_config(name):
    with open(os.path.join(ROOT, "spec", "data", "world_config.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if row["Name"] == name:
                return float(row["Value"])
    raise KeyError(name)


# ---------------------------------------------------------------- import
def import_task(filename, dest_path, dest_name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", dest_path)
    task.set_editor_property("destination_name", dest_name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    if options is not None:
        task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    paths = list(task.get_editor_property("imported_object_paths"))
    if not paths:
        raise RuntimeError(f"import produced nothing: {filename}")
    return unreal.load_asset(paths[0])


def import_mesh(asset_id, folder):
    fbx = os.path.join(EXPORT_DIR, f"SM_{asset_id}.fbx")
    if not os.path.isfile(fbx):
        raise FileNotFoundError(fbx)
    # Use the legacy FBX importer: fixed, scriptable options and known socket handling.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    apply_mesh_import_settings(ui.get_editor_property("static_mesh_import_data"))

    # Re-importing over an existing asset reuses the settings stored on that asset, so overwrite
    # them too; otherwise a changed setting here silently has no effect.
    existing_path = f"{folder}/SM_{asset_id}"
    if unreal.EditorAssetLibrary.does_asset_exist(existing_path):
        existing = unreal.load_asset(existing_path)
        data = existing.get_editor_property("asset_import_data")
        if isinstance(data, unreal.FbxStaticMeshImportData):
            apply_mesh_import_settings(data)
    return import_task(fbx, folder, f"SM_{asset_id}", ui)


# Fixed FBX import settings, verified by the axis test (art/blender/axis_test.py, --id axis_test).
# convert_scene maps Blender (x, y, z) to Unreal (x, -y, z); yaw +90 then puts the Blender nose (+Y)
# on Unreal +X (up the screen) and Blender right (+X) on Unreal +Y. A rotation, so nothing is mirrored.
MESH_IMPORT_SETTINGS = {
    "combine_meshes": True,
    "auto_generate_collision": False,
    "convert_scene": True,
    "force_front_x_axis": False,
    "convert_scene_unit": False,
    "import_uniform_scale": 1.0,
    "import_translation": unreal.Vector(0, 0, 0),
    "import_rotation": unreal.Rotator(roll=0, pitch=0, yaw=90),
}


def apply_mesh_import_settings(data):
    for k, v in MESH_IMPORT_SETTINGS.items():
        data.set_editor_property(k, v)


def restore_socket_names(mesh):
    """FBX import strips 'SOCKET_'; put it back so names match Blender and CLAUDE.md."""
    for s in all_sockets(mesh):
        name = str(s.get_editor_property("socket_name"))
        if not name.startswith("SOCKET_"):
            unreal.StgAssetTools.set_static_mesh_socket_name(s, "SOCKET_" + name)


def all_sockets(mesh):
    # StaticMesh.Sockets is protected from Python; untagged sockets all have the tag "".
    return list(mesh.get_sockets_by_tag(""))


def ensure_master_material():
    """M_StgTier1: BaseColor texture, Roughness, and Emissive texture x EmissiveStrength.
    Upgraded in place when an older version lacks a parameter, so existing instances keep their parent."""
    mel = unreal.MaterialEditingLibrary
    if unreal.EditorAssetLibrary.does_asset_exist(MASTER_MATERIAL):
        mat = unreal.load_asset(MASTER_MATERIAL)
    else:
        folder, name = MASTER_MATERIAL.rsplit("/", 1)
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
        tex.set_editor_property("parameter_name", "BaseColor")
        mel.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 250)
        rough.set_editor_property("parameter_name", "Roughness")
        rough.set_editor_property("default_value", 0.45)
        mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    if "Emissive" not in [str(n) for n in mel.get_texture_parameter_names(mat)]:
        etex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 400)
        etex.set_editor_property("parameter_name", "Emissive")
        etex.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/Black"))
        strength = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 650)
        strength.set_editor_property("parameter_name", "EmissiveStrength")
        strength.set_editor_property("default_value", 4.0)
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 450)
        mel.connect_material_expressions(etex, "RGB", mul, "A")
        mel.connect_material_expressions(strength, "", mul, "B")
        mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        log("M_StgTier1: added Emissive x EmissiveStrength")
    # Pickups (trophies) are drawn with instanced meshes; without this flag the engine falls back
    # to its default material for them.
    if not mat.get_editor_property("used_with_instanced_static_meshes"):
        mat.set_editor_property("used_with_instanced_static_meshes", True)
        log("M_StgTier1: enabled for instanced static meshes")
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def import_texture(png, folder, name):
    tex = import_task(png, folder, name)
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    # Small and always on screen: keep every mip resident (also makes headless captures sharp).
    tex.set_editor_property("never_stream", True)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex


def apply_cutout_material(asset_id, folder, mesh):
    # Tier 1 assets: the cutout. Assets built from a 3D model (art/blender/lib/imported.py): the
    # model's own base color and emissive mask in art/export/textures/.
    model_tex = os.path.join(EXPORT_DIR, "textures", f"{asset_id}_basecolor.png")
    if os.path.isfile(model_tex):
        png = model_tex
        emis_png = os.path.join(EXPORT_DIR, "textures", f"{asset_id}_emissive.png")
    else:
        png = os.path.join(CUTOUT_DIR, f"{asset_id}.png")
        emis_png = os.path.join(CUTOUT_DIR, f"{asset_id}_emissive.png")
    if not os.path.isfile(png):
        return None
    tex = import_texture(png, folder, f"T_{asset_id}")
    emis = import_texture(emis_png, folder, f"T_{asset_id}_E") if os.path.isfile(emis_png) else None

    master = ensure_master_material()
    mi_path = f"{folder}/MI_{asset_id}"
    if unreal.EditorAssetLibrary.does_asset_exist(mi_path):
        mi = unreal.load_asset(mi_path)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            f"MI_{asset_id}", folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, "BaseColor", tex)
    if emis:
        unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, "Emissive", emis)
    unreal.MaterialEditingLibrary.update_material_instance(mi)
    mesh.set_material(0, mi)
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    return mi


# ---------------------------------------------------------------- verify
def verify(asset, mesh):
    upm = world_config("UnitsPerMeter")
    box = mesh.get_bounding_box()
    mn, mx = box.min, box.max
    size = (mx.x - mn.x, mx.y - mn.y, mx.z - mn.z)
    sockets = {}
    for s in all_sockets(mesh):
        loc = s.get_editor_property("relative_location")
        sockets[str(s.get_editor_property("socket_name"))] = [round(loc.x, 3), round(loc.y, 3), round(loc.z, 3)]

    # Manifest: width = lateral (Unreal Y), length = forward (Unreal X).
    tw, tl = asset["size_m"]["width"] * upm, asset["size_m"]["length"] * upm
    checks = []

    def check(ok, label, detail):
        checks.append({"ok": bool(ok), "check": label, "detail": detail})
        log(f"[{'PASS' if ok else 'FAIL'}] {label}: {detail}")

    check(size[0] <= tl * (1 + DIM_TOLERANCE) and size[1] <= tw * (1 + DIM_TOLERANCE),
          "bounds fit size_m (X = length, Y = width)",
          f"X {size[0]:.1f} uu, Y {size[1]:.1f} uu (max {tl:g} x {tw:g})")
    check(max(size[0] / tl, size[1] / tw) >= 1 - DIM_TOLERANCE, "bounds fill size_m on the tighter axis",
          f"{max(size[0] / tl, size[1] / tw) * 100:.1f}%")
    ctol = max(5.0, 0.003 * max(tl, tw))   # same rule as tools/validate_asset.py (0.3% of size, >= 5 cm)
    check(abs(mn.x + mx.x) / 2 <= ctol and abs(mn.y + mx.y) / 2 <= ctol, "origin centered in XY",
          f"center ({(mn.x + mx.x) / 2:.1f}, {(mn.y + mx.y) / 2:.1f}) uu, tolerance {ctol:.0f} uu")
    for name in asset.get("sockets", []):
        check(name in sockets, f"socket {name}", str(sockets.get(name)))

    if asset["id"] == "axis_test":
        L, W = asset["size_m"]["length"], asset["size_m"]["width"]
        tip, right, top = sockets.get("SOCKET_Tip"), sockets.get("SOCKET_Right"), sockets.get("SOCKET_Top")
        near = lambda a, b: a is not None and all(abs(x - y) < 0.5 for x, y in zip(a, b))
        check(near(tip, [L / 2 * upm, 0, 0]), "nose points +X (up the screen), 1 m = 100 uu", str(tip))
        check(near(right, [0, W / 2 * upm, 0]), "ship right is +Y (screen right)", str(right))
        check(top is not None and top[2] > 0 and abs(top[0]) < 0.5 and abs(top[1]) < 0.5, "top is +Z", str(top))

    return {"bounds_min": [mn.x, mn.y, mn.z], "bounds_max": [mx.x, mx.y, mx.z], "size_uu": size,
            "sockets": sockets, "checks": checks, "ok": all(c["ok"] for c in checks)}


# ---------------------------------------------------------------- capture
def open_preview_level():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(PREVIEW_LEVEL):
        les.load_level(PREVIEW_LEVEL)
    else:
        les.new_level(PREVIEW_LEVEL)
        les.save_current_level()
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def capture(asset, mesh, report):
    os.makedirs(CAPTURE_DIR, exist_ok=True)
    world = open_preview_level()
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("STG_"):
            eas.destroy_actor(a)

    upm = world_config("UnitsPerMeter")
    spawned = []

    def spawn(cls, label, loc=unreal.Vector(0, 0, 0), rot=unreal.Rotator(0, 0, 0)):
        a = eas.spawn_actor_from_class(cls, loc, rot)
        a.set_actor_label(label)
        spawned.append(a)
        return a

    ship = spawn(unreal.StaticMeshActor, "STG_Mesh")
    ship.static_mesh_component.set_static_mesh(mesh)

    # Axis markers: a cube on +X (up the screen) and a sphere on +Y (screen right), 1 m each.
    length_uu = asset["size_m"]["length"] * upm
    width_uu = asset["size_m"]["width"] * upm
    marker_scale = max(length_uu, width_uu) / 1000.0
    cube = spawn(unreal.StaticMeshActor, "STG_MarkerPlusX", unreal.Vector(length_uu * 0.75, 0, 0))
    cube.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    cube.set_actor_scale3d(unreal.Vector(marker_scale, marker_scale, marker_scale))
    sph = spawn(unreal.StaticMeshActor, "STG_MarkerPlusY", unreal.Vector(0, width_uu * 0.9, 0))
    sph.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Sphere"))
    sph.set_actor_scale3d(unreal.Vector(marker_scale, marker_scale, marker_scale))

    sun = spawn(unreal.DirectionalLight, "STG_Sun", rot=unreal.Rotator(roll=0, pitch=-60, yaw=-30))
    sun.light_component.set_editor_property("intensity", 2.5)
    sky = spawn(unreal.SkyLight, "STG_Sky")
    sky.light_component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    sky.light_component.set_editor_property("intensity", 0.5)

    extent = max(length_uu, width_uu) * 1.8
    # Pitch -90, yaw 0: looking straight down; image up = +X, image right = +Y.
    cap = spawn(unreal.SceneCapture2D, "STG_TopDownOrtho", unreal.Vector(0, 0, 10000),
                unreal.Rotator(roll=0, pitch=-90, yaw=0))
    comp = cap.capture_component2d
    comp.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
    comp.set_editor_property("ortho_width", extent)
    comp.set_editor_property("capture_every_frame", False)
    comp.set_editor_property("capture_on_movement", False)
    # Freshly imported textures and recompiled shaders finish asynchronously; wait for them
    # (and again right before rendering).
    unreal.StgAssetTools.finish_all_compilation()
    return dict(world=world, eas=eas, comp=comp, cube=cube, sph=sph, upm=upm, extent=extent,
                length_uu=length_uu, width_uu=width_uu)


def render_captures(asset, report, st):
    world, eas, comp, cube, sph, upm, extent = st["world"], st["eas"], st["comp"], st["cube"], st["sph"], st["upm"], st["extent"]
    length_uu, width_uu = st["length_uu"], st["width_uu"]
    # Shaders compile on demand: a capture requests them, then we wait. Repeat until settled.
    warm = unreal.RenderingLibrary.create_render_target2d(world, 256, 256, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    comp.set_editor_property("texture_target", warm)
    for source in (unreal.SceneCaptureSource.SCS_BASE_COLOR, unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR) * 3:
        comp.set_editor_property("capture_source", source)
        comp.capture_scene()
        unreal.StgAssetTools.finish_all_compilation()
    res = 1024
    shots = {}
    for tag, source in (("basecolor", unreal.SceneCaptureSource.SCS_BASE_COLOR),
                        ("lit", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)):
        rt = unreal.RenderingLibrary.create_render_target2d(
            world, res, res, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB, unreal.LinearColor(0, 0, 0, 1))
        comp.set_editor_property("capture_source", source)
        comp.set_editor_property("texture_target", rt)
        if tag == "lit":
            pps = comp.get_editor_property("post_process_settings")
            pps.set_editor_property("override_auto_exposure_method", True)
            pps.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
            pps.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
            pps.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
            pps.set_editor_property("override_auto_exposure_bias", True)
            pps.set_editor_property("auto_exposure_bias", 0.0)
            comp.set_editor_property("post_process_settings", pps)
        for _ in range(3):  # a few captures so streaming and shaders settle
            comp.capture_scene()
        name = f"{asset['id']}_{tag}.png"
        unreal.RenderingLibrary.export_render_target(world, rt, CAPTURE_DIR, name)
        shots[tag] = os.path.join(CAPTURE_DIR, name)
        log(f"captured {shots[tag]}")

    # Game-scale view: the battle window (WindowWidth x WindowHeight m, world_config.csv) at its
    # 1080p pixel size, with the asset at the window center. Markers removed so only the asset shows.
    for a in (cube, sph):
        eas.destroy_actor(a)
    win_w, win_h = world_config("WindowWidth"), world_config("WindowHeight")
    px_h = 1080
    px_w = round(px_h * win_w / win_h)
    rt = unreal.RenderingLibrary.create_render_target2d(
        world, px_w, px_h, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB, unreal.LinearColor(0, 0, 0, 1))
    comp.set_editor_property("ortho_width", win_w * upm)
    comp.set_editor_property("texture_target", rt)
    for _ in range(3):
        comp.capture_scene()
    name = f"{asset['id']}_gameview.png"
    unreal.RenderingLibrary.export_render_target(world, rt, CAPTURE_DIR, name)
    shots["gameview"] = os.path.join(CAPTURE_DIR, name)
    log(f"captured {shots['gameview']} ({px_w}x{px_h} px = {win_w:g} x {win_h:g} m)")

    report["capture"] = {"files": shots, "ortho_width_uu": extent, "resolution": res,
                         "uu_per_pixel": extent / res, "image_up": "+X", "image_right": "+Y",
                         "marker_plus_x_uu": [length_uu * 0.75, 0, 0], "marker_plus_y_uu": [0, width_uu * 0.9, 0]}
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()


# ---------------------------------------------------------------- main
def import_audio(quit_after):
    """Import every generated sound (art/manifest.yaml `audio:`) as /Game/Audio/SW_<id>."""
    folder = "/Game/Audio"
    ok = True
    for entry in load_manifest().get("audio", []):
        name = f"SW_{entry['id']}"
        wav = os.path.join(ROOT, "audio", "export", f"{name}.wav")
        if not os.path.exists(wav):
            log(f"missing {wav} (run tools/gen_audio.py)")
            ok = False
            continue
        sound = import_task(wav, folder, name)
        sound.set_editor_property("looping", bool(entry.get("loop", False)))
        unreal.EditorAssetLibrary.save_loaded_asset(sound)
        log(f"imported {folder}/{name} ({sound.get_editor_property('duration'):.2f} s, loop {bool(entry.get('loop', False))})")
    log(f"RESULT {'OK' if ok else 'FAILED'} (audio)")
    if quit_after:
        unreal.SystemLibrary.quit_editor()


def main():
    args = parse_args()
    if args["audio"]:
        import_audio(args["quit"])
        return
    asset = get_asset(args["id"])
    folder = f"{asset.get('unreal_folder', '/Game/Art')}/{args['id']}"
    log(f"importing {args['id']} -> {folder}")

    if args["capture_only"]:
        mesh = unreal.load_asset(f"{folder}/SM_{args['id']}")
    else:
        mesh = import_mesh(args["id"], folder)
        restore_socket_names(mesh)
        apply_cutout_material(args["id"], folder, mesh)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)

    report = verify(asset, mesh)

    def finish():
        os.makedirs(CAPTURE_DIR, exist_ok=True)
        with open(os.path.join(CAPTURE_DIR, f"{args['id']}_report.json"), "w", encoding="utf-8") as f:
            json.dump(report, f, indent=2)
        log(f"RESULT {'OK' if report['ok'] else 'FAILED'} ({args['id']})")
        if args["quit"]:
            unreal.SystemLibrary.quit_editor()

    if not args["capture"]:
        finish()
        return
    state = capture(asset, mesh, report)
    render_captures(asset, report, state)
    finish()


try:
    main()
except Exception as e:  # make failures visible in -stdout logs, then still quit
    log(f"RESULT FAILED with exception: {e!r}")
    import traceback
    traceback.print_exc()
    if "--no-quit" not in sys.argv:
        unreal.SystemLibrary.quit_editor()
