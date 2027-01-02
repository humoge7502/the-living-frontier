"""Targeted reimport of the refined T_Regolith_N.png (normal-map settings preserved).
Does NOT touch meshes or other textures. Writes .git/reimport_regolith.txt.
"""
import unreal

PNG = r"C:\Users\shubh\game\Art\Source\textures\T_Regolith_N.png"
DEST = "/Game/Art/Textures"
NAME = "T_Regolith_N"
OUT = r"C:\Users\shubh\game\.git\reimport_regolith.txt"
lines = []

try:
    task = unreal.AssetImportTask()
    task.filename = PNG
    task.destination_path = DEST
    task.destination_name = NAME
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    tex = unreal.EditorAssetLibrary.load_asset(f"{DEST}/{NAME}")
    if tex is None:
        lines.append("ERROR: texture did not load after import")
    else:
        try:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        except Exception as e:
            lines.append(f"settings warning: {e}")
        unreal.EditorAssetLibrary.save_asset(f"{DEST}/{NAME}")
        lines.append(f"OK reimported {DEST}/{NAME}")
except Exception as e:
    lines.append(f"FAILED: {e}")

with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("[LFReimport] " + " | ".join(lines))
