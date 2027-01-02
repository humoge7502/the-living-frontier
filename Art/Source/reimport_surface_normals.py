"""Targeted reimport of the refined terrain layer normal maps (normal compression).
Replaces only the 4 *_N texture assets; does not touch meshes/materials.
Writes .git/reimport_surface_normals.txt. The headless commandlet may assert in Slate
AFTER saving - check the uasset mtimes / the OK lines, not the process exit code.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\reimport_surface_normals.txt"
NAMES = ["T_Regolith_N", "T_Rock_N", "T_Moss_N", "T_DampSoil_N"]
SRC_DIR = r"C:\Users\shubh\game\Art\Source\textures"
DEST = "/Game/Art/Textures"
lines = []

for name in NAMES:
    png = SRC_DIR + "\\" + name + ".png"
    try:
        task = unreal.AssetImportTask()
        task.filename = png
        task.destination_path = DEST
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

        tex = unreal.EditorAssetLibrary.load_asset(f"{DEST}/{name}")
        if tex is not None:
            try:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                tex.set_editor_property("srgb", False)
                tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
            except Exception as e:
                lines.append(f"{name}: settings warning: {e}")
            unreal.EditorAssetLibrary.save_asset(f"{DEST}/{name}")
            lines.append(f"OK {name}")
        else:
            lines.append(f"FAIL {name}: not loaded after import")
    except Exception as e:
        lines.append(f"ERROR {name}: {e}")

with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("[LFReimportAll] " + " | ".join(lines))
