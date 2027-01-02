"""Targeted reimport of the nine packed PBR mask maps (R=AO, G=roughness, B=height).

Art/Source/generate_textures.py rewrites T_*_M.png for the nine field surfaces.
This updates only those texture assets (masks compression, linear, sRGB off) and
saves each package. It never deletes Game/Content/Art/Meshes, so it can run
without triggering the headless Slate assert that the full import path hits.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\reimport_mask_textures.txt"
SRC_DIR = r"C:\Users\shubh\game\Art\Source\textures"
DEST = "/Game/Art/Textures"

MASKS = [
    "T_Regolith_M", "T_Rock_M", "T_Moss_M", "T_DampSoil_M", "T_Bark_M",
    "T_Crystal_M", "T_Suit_M", "T_Metal_M", "T_Chitin_M",
]

lines = []
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_one(name: str) -> None:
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
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    except Exception as exc:  # settings are non-fatal if import itself succeeded
        lines.append(f"WARN {name}: settings: {exc}")

    try:
        unreal.EditorAssetLibrary.save_asset(f"{DEST}/{name}", only_if_is_dirty=False)
    except Exception as exc:
        lines.append(f"WARN {name}: save: {exc}")
    lines.append(f"OK {name}")


for asset_name in MASKS:
    try:
        import_one(asset_name)
    except Exception as exc:
        lines.append(f"ERROR {asset_name}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFMaskReimport] " + " | ".join(lines))
