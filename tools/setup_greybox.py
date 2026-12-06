"""Create the greybox content the C++ expects (run inside the Unreal Editor, safe to re-run).

  UnrealEditor-Cmd.exe stg.uproject -ExecutePythonScript="tools/setup_greybox.py" -unattended -nosplash -stdout

Creates:
  /Game/Greybox/M_StgUnlit              unlit, vector param "Color" -> emissive, usable on instanced meshes
  /Game/Greybox/M_StgUnlitTranslucent   unlit translucent, "Color" + scalar "Opacity"
  /Game/Maps/L_Battle                   empty battle level: one key light, manual exposure
The game mode is set globally in Config/DefaultEngine.ini (GlobalDefaultGameMode).
"""
import unreal

GREYBOX = "/Game/Greybox"
LEVEL = "/Game/Maps/L_Battle"


def log(msg):
    unreal.log(f"STG: {msg}")


def make_unlit(name, translucent):
    path = f"{GREYBOX}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, GREYBOX, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mel = unreal.MaterialEditingLibrary
    color = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if translucent:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        opacity = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 200)
        opacity.set_editor_property("parameter_name", "Opacity")
        opacity.set_editor_property("default_value", 0.3)
        mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log(f"created {path}")


def make_level():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(LEVEL):
        les.load_level(LEVEL)
    else:
        les.new_level(LEVEL)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("STG_"):
            eas.destroy_actor(a)

    key = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-60, yaw=-30))
    key.set_actor_label("STG_KeyLight")
    key.light_component.set_editor_property("intensity", 3.0)
    key.light_component.set_editor_property("cast_shadows", False)

    ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_actor_label("STG_PostProcess")
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    s.set_editor_property("override_auto_exposure_method", True)
    s.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    s.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
    s.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
    s.set_editor_property("override_auto_exposure_bias", True)
    s.set_editor_property("auto_exposure_bias", 0.0)
    s.set_editor_property("override_bloom_intensity", True)
    s.set_editor_property("bloom_intensity", 0.2)
    s.set_editor_property("override_motion_blur_amount", True)
    s.set_editor_property("motion_blur_amount", 0.0)
    ppv.set_editor_property("settings", s)

    les.save_current_level()
    log(f"saved {LEVEL}")


try:
    make_unlit("M_StgUnlit", False)
    make_unlit("M_StgUnlitTranslucent", True)
    make_level()
    log("RESULT OK")
except Exception as e:
    log(f"RESULT FAILED {e!r}")
    import traceback
    traceback.print_exc()
unreal.SystemLibrary.quit_editor()
