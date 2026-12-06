"""Create the background assets and clear the old placed background (run inside the Unreal Editor).

  python tools/slice_bg_sheets.py        # cut-outs + star tile (art/refs/cutouts/bg)
  python tools/build_bg_atlas.py         # art/export/bg_atlas.png + .csv
  UnrealEditor-Cmd.exe stg.uproject -ExecutePythonScript="tools/setup_background.py" -unattended -stdout

Creates under /Game/Background (safe to re-run):
  T_BgAtlas      art/export/bg_atlas.png (sRGB, never streamed)
  T_BgStars      art/refs/cutouts/bg/starfield_tile.png (wraps)
  M_StgBgAtlas   unlit, masked, for instanced static meshes. UV = TexCoord * (custom data 2, 3) +
                 (custom data 0, 1) picks one piece of the atlas. Color = lerp(gray, rgb, Saturation) *
                 Brightness; alpha -> opacity mask.
  M_StgBgStars   unlit, opaque. UV from world position: U = Y / TileUU, V = -(X + ScrollUU) / TileUU, so
                 the tile repeats every TileUU and moves down the screen as ScrollUU grows.
The game sets Brightness, Saturation, TileUU and ScrollUU from world_config.csv (AStgBackgroundScroller).
Also removes the old background: actors tagged StgBg / StgStarfield / StgBackground from L_Battle and
the old assets (Sprites/, M_StgSprite, M_StgStarfield, MI_Starfield, T_bg_starfield_tile).
"""
import os

import unreal

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
BG = "/Game/Background"
LEVEL = "/Game/Maps/L_Battle"
OLD_ASSETS = [f"{BG}/Sprites", f"{BG}/M_StgSprite", f"{BG}/M_StgStarfield", f"{BG}/MI_Starfield", f"{BG}/T_bg_starfield_tile"]
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log(f"STG: {msg}")


def import_texture(png, name, wrap):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", png)
    task.set_editor_property("destination_path", BG)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex = unreal.load_asset(f"{BG}/{name}")
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("never_stream", True)
    addr = unreal.TextureAddress.TA_WRAP if wrap else unreal.TextureAddress.TA_CLAMP
    tex.set_editor_property("address_x", addr)
    tex.set_editor_property("address_y", addr)
    eal.save_loaded_asset(tex)
    return tex


def new_material(name):
    path = f"{BG}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, BG, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    return mat


def node(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def scalar(mat, name, default, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=default)


def link(a, out, b, inp):
    if not mel.connect_material_expressions(a, out, b, inp):
        raise RuntimeError(f"cannot connect {a.get_name()}.{out} -> {b.get_name()}.{inp}")


def grade(mat, rgb_node, rgb_out, x, y):
    """lerp(luminance, rgb, Saturation) * Brightness. Returns the node to feed into Emissive."""
    lum_w = node(mat, unreal.MaterialExpressionConstant3Vector, x, y + 200, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
    dot = node(mat, unreal.MaterialExpressionDotProduct, x + 200, y + 150)
    link(rgb_node, rgb_out, dot, "A")
    link(lum_w, "", dot, "B")
    sat = scalar(mat, "Saturation", 0.5, x + 200, y + 300)
    lerp = node(mat, unreal.MaterialExpressionLinearInterpolate, x + 400, y)
    link(dot, "", lerp, "A")
    link(rgb_node, rgb_out, lerp, "B")
    link(sat, "", lerp, "Alpha")
    bright = scalar(mat, "Brightness", 0.42, x + 400, y + 250)
    mul = node(mat, unreal.MaterialExpressionMultiply, x + 600, y)
    link(lerp, "", mul, "A")
    link(bright, "", mul, "B")
    return mul


def make_atlas_material(atlas):
    mat = new_material("M_StgBgAtlas")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.4)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    cd = [node(mat, unreal.MaterialExpressionPerInstanceCustomData, -1400, i * 110, data_index=i) for i in range(4)]
    offset = node(mat, unreal.MaterialExpressionAppendVector, -1200, 40)
    link(cd[0], "", offset, "A")
    link(cd[1], "", offset, "B")
    size = node(mat, unreal.MaterialExpressionAppendVector, -1200, 260)
    link(cd[2], "", size, "A")
    link(cd[3], "", size, "B")
    tc = node(mat, unreal.MaterialExpressionTextureCoordinate, -1200, -120)
    mul = node(mat, unreal.MaterialExpressionMultiply, -1000, 0)
    link(tc, "", mul, "A")
    link(size, "", mul, "B")
    uv = node(mat, unreal.MaterialExpressionAdd, -850, 40)
    link(mul, "", uv, "A")
    link(offset, "", uv, "B")
    tex = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -650, 0, parameter_name="Atlas", texture=atlas)
    link(uv, "", tex, "UVs")
    out = grade(mat, tex, "RGB", -400, 0)
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(tex, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def make_star_material(stars):
    mat = new_material("M_StgBgStars")
    wp = node(mat, unreal.MaterialExpressionWorldPosition, -1500, 0)
    mx = node(mat, unreal.MaterialExpressionComponentMask, -1300, -60, r=True, g=False, b=False, a=False)
    my = node(mat, unreal.MaterialExpressionComponentMask, -1300, 100, r=False, g=True, b=False, a=False)
    link(wp, "", mx, "")
    link(wp, "", my, "")
    tile = scalar(mat, "TileUU", 170000.0, -1300, 260)
    scroll = scalar(mat, "ScrollUU", 0.0, -1300, -220)
    u = node(mat, unreal.MaterialExpressionDivide, -1100, 100)
    link(my, "", u, "A")
    link(tile, "", u, "B")
    xs = node(mat, unreal.MaterialExpressionAdd, -1100, -120)
    link(mx, "", xs, "A")
    link(scroll, "", xs, "B")
    xt = node(mat, unreal.MaterialExpressionDivide, -950, -120)
    link(xs, "", xt, "A")
    link(tile, "", xt, "B")
    neg = node(mat, unreal.MaterialExpressionConstant, -950, -260, r=-1.0)
    v = node(mat, unreal.MaterialExpressionMultiply, -800, -120)
    link(xt, "", v, "A")
    link(neg, "", v, "B")
    uv = node(mat, unreal.MaterialExpressionAppendVector, -650, 0)
    link(u, "", uv, "A")
    link(v, "", uv, "B")
    tex = node(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 0, parameter_name="Stars", texture=stars)
    link(uv, "", tex, "UVs")
    out = grade(mat, tex, "RGB", -200, 0)
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def clear_old_background():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    les.load_level(LEVEL)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    removed = 0
    for a in eas.get_all_level_actors():
        if any(str(t) in ("StgBg", "StgStarfield", "StgBackground") for t in a.tags):
            eas.destroy_actor(a)
            removed += 1
    les.save_current_level()
    log(f"removed {removed} old background actors from {LEVEL}")
    for path in OLD_ASSETS:
        if eal.does_directory_exist(path):
            eal.delete_directory(path)
            log(f"deleted folder {path}")
        elif eal.does_asset_exist(path):
            eal.delete_asset(path)
            log(f"deleted {path}")


def main():
    atlas = import_texture(os.path.join(ROOT, "art", "export", "bg_atlas.png"), "T_BgAtlas", wrap=False)
    stars = import_texture(os.path.join(ROOT, "art", "refs", "cutouts", "bg", "starfield_tile.png"), "T_BgStars", wrap=True)
    make_atlas_material(atlas)
    make_star_material(stars)
    log("textures and materials ready")
    clear_old_background()
    log("RESULT OK")


try:
    main()
except Exception as e:
    log(f"RESULT FAILED {e!r}")
    import traceback
    traceback.print_exc()
unreal.SystemLibrary.quit_editor()
