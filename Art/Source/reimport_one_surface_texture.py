"""Import/reimport one terrain surface texture selected by environment variables.

LF_IMPORT_NAME   e.g. T_Moss_N
LF_IMPORT_NORMAL 1 for a normal map, 0 for color

One asset per editor process avoids the headless AssetTools/Interchange crash
observed when several import tasks are submitted in one Python commandlet.
Writes .git/import_one_<name>.txt with OK/FAIL.
"""
import os

import unreal

NAME = os.environ.get("LF_IMPORT_NAME", "").strip()
IS_NORMAL = os.environ.get("LF_IMPORT_NORMAL", "0").strip() == "1"
SRC_DIR = r"C:\Users\shubh\game\Art\Source\textures"
DEST = "/Game/Art/Textures"
OUT = rf"C:\Users\shubh\game\.git\import_one_{NAME}.txt"

if not NAME:
    raise SystemExit("LF_IMPORT_NAME is required")

lines = [f"START {NAME} normal={IS_NORMAL}"]
try:
    png = os.path.join(SRC_DIR, NAME + ".png")
    task = unreal.AssetImportTask()
    task.filename = png
    task.destination_path = DEST
    task.destination_name = NAME
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    tex = unreal.EditorAssetLibrary.load_asset(f"{DEST}/{NAME}")
    if tex is None:
        lines.append(f"FAIL {NAME}: not loaded")
    else:
        if IS_NORMAL:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        else:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        unreal.EditorAssetLibrary.save_asset(f"{DEST}/{NAME}", only_if_is_dirty=False)
        lines.append(f"OK {NAME}")
except Exception as exc:
    lines.append(f"ERROR {NAME}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFImportOne] " + " | ".join(lines))
