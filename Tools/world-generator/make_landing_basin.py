"""Generate /Game/Materials/* (Phase 1 blockout PBR-ish mats) + /Game/Maps/LandingBasin.

Run via: UnrealEditor-Cmd <uproject> -run=pythonscript -script=<this file> -unattended -nullrhi -NoSound
Idempotent-ish: existing assets are reused; level is recreated fresh.
World content itself is spawned at BeginPlay by ALFBlockoutGenerator (seeded, reproducible).
"""
import unreal

MAT_DIR = "/Game/Materials"
LEVEL_PATH = "/Game/Maps/LandingBasin"


def make_material(name, color, roughness=0.9, emissive=None):
    full = f"{MAT_DIR}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.log_warning(f"LF_MAT reuse {full}")
        return unreal.load_asset(full)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary
    c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, -120)
    c.constant = unreal.LinearColor(color[0], color[1], color[2], 1.0)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 60)
    r.set_editor_property("r", roughness)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if emissive is not None:
        e = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 220)
        e.constant = unreal.LinearColor(emissive[0], emissive[1], emissive[2], 1.0)
        mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log_warning(f"LF_MAT created {full}")
    return mat


def spawn(cls_path, location, rotation=None, label=None):
    cls = unreal.load_object(None, cls_path) if isinstance(cls_path, str) else cls_path
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(0, 0, 0))
    if label and actor:
        actor.set_actor_label(label)
    return actor


def main():
    make_material("M_Ground", (0.16, 0.22, 0.10), 0.95)
    make_material("M_Rock", (0.32, 0.33, 0.35), 0.9)
    make_material("M_Trunk", (0.30, 0.19, 0.10), 0.9)
    make_material("M_Canopy", (0.10, 0.30, 0.12), 0.9)
    make_material("M_Crystal", (0.05, 0.45, 0.55), 0.35, emissive=(0.1, 1.6, 1.9))
    make_material("M_Grazer", (0.45, 0.38, 0.25), 0.95)
    make_material("M_Predator", (0.42, 0.12, 0.08), 0.85)

    if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
        unreal.EditorAssetLibrary.delete_asset(LEVEL_PATH)
    ok = unreal.EditorLevelLibrary.new_level(LEVEL_PATH)
    unreal.log_warning(f"LF_LEVEL new_level={ok} path={LEVEL_PATH}")

    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 800),
                unreal.Rotator(pitch=-48.0, yaw=35.0, roll=0.0), "LF_Sun")
    if sun:
        sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        sun.light_component.set_intensity(3.0)

    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500), label="LF_SkyLight")
    if sky:
        sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        sky.light_component.set_intensity(0.7)

    spawn("/Script/LFWorld.LFBlockoutGenerator", unreal.Vector(0, 0, 0), label="LF_BlockoutGenerator")
    spawn("/Script/LFWorld.LFDayCycle", unreal.Vector(0, 0, 0), label="LF_DayCycle")
    spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), label="LF_Fog")
    spawn(unreal.PlayerStart, unreal.Vector(0, 0, 250),
          unreal.Rotator(pitch=0.0, yaw=35.0, roll=0.0), "LF_PlayerStart")

    saved = unreal.EditorLevelLibrary.save_current_level()
    unreal.log_warning(f"LF_LEVEL_OK saved={saved} path={LEVEL_PATH}")


main()
