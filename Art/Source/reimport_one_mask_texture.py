"""Import one packed PBR mask map (TC_MASKS, linear, sRGB off) selected by LF_IMPORT_NAME.

The multi-texture reimport_mask_textures.py can hit the headless Slate
CurrentApplication assert after saving the first asset; running one mask per
editor process is the reliable path. Writes .git/import_one_<name>.txt with
OK/FAIL and the final compression_settings / srgb values it applied.

Env: LF_IMPORT_NAME  e.g. T_Metal_M
"""
import os

import unreal

NAME = os.environ.get("LF_IMPORT_NAME", "").strip()
SRC_DIR = r"C:\Users\shubh\game\Art\Source\textures"
DEST = "/Game/Art/Textures"
OUT = rf"C:\Users\shubh\game\.git\import_one_{NAME}.txt"

if not NAME:
    raise SystemExit("LF_IMPORT_NAME is required")

lines = [f"START mask {NAME}"]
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
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        unreal.EditorAssetLibrary.save_asset(f"{DEST}/{NAME}", only_if_is_dirty=False)
        cs = tex.get_editor_property("compression_settings")
        srgb = tex.get_editor_property("srgb")
        lines.append(f"OK {NAME} comp={cs} srgb={srgb}")
except Exception as exc:  # noqa: BLE001
    lines.append(f"ERROR {NAME}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFMaskOne] " + " | ".join(lines))
