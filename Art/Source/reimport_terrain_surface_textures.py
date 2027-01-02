"""Targeted reimport of the eight terrain surface color/normal maps.

The despeckle pass writes T_Regolith/Rock/Moss/DampSoil _BC.png and _N.png.
This updates only those texture assets, sets color vs normal compression, and
saves each package. The headless commandlet can assert in Slate AFTER saving;
verify the output file and uasset mtimes rather than trusting process exit.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\reimport_terrain_surface_textures.txt"
SRC_DIR = r"C:\Users\shubh\game\Art\Source\textures"
DEST = "/Game/Art/Textures"

COLORS = ["T_Regolith_BC", "T_Rock_BC", "T_Moss_BC", "T_DampSoil_BC"]
NORMALS = ["T_Regolith_N", "T_Rock_N", "T_Moss_N", "T_DampSoil_N"]

lines = []
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_one(name: str, normal: bool) -> None:
    png = SRC_DIR + "\\" + name + ".png"
    task = unreal.AssetImportTask()
    task.filename = png
    task.destination_path = DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tools.import_asset_tasks([task])

    tex = unreal.EditorAssetLibrary.load_asset(f"{DEST}/{name}")
    if tex is None:
        lines.append(f"FAIL {name}: not loaded after import")
        return

    try:
        if normal:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        else:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    except Exception as exc:  # settings are non-fatal if import itself succeeded
        lines.append(f"WARN {name}: settings: {exc}")

    try:
        unreal.EditorAssetLibrary.save_asset(f"{DEST}/{name}", only_if_is_dirty=False)
    except Exception as exc:
        lines.append(f"WARN {name}: save: {exc}")
    lines.append(f"OK {name}")


for asset_name in COLORS:
    try:
        import_one(asset_name, False)
    except Exception as exc:
        lines.append(f"ERROR {asset_name}: {exc}")

for asset_name in NORMALS:
    try:
        import_one(asset_name, True)
    except Exception as exc:
        lines.append(f"ERROR {asset_name}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFSurfaceReimport] " + " | ".join(lines))
