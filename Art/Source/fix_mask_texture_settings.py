"""Enforce TC_MASKS / linear / WORLD group on the nine packed PBR mask textures.

The headless Interchange import can hit the Slate CurrentApplication assert right after
the package is saved, before a Python follow-up can set compression flags. This script
performs NO asset import - it only loads the already-saved mask assets, applies the
linear mask settings, re-saves, and logs the resulting values to
.git/fix_mask_texture_settings.txt.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\fix_mask_texture_settings.txt"
DEST = "/Game/Art/Textures"
MASKS = [
    "T_Regolith_M", "T_Rock_M", "T_Moss_M", "T_DampSoil_M", "T_Bark_M",
    "T_Crystal_M", "T_Suit_M", "T_Metal_M", "T_Chitin_M",
]

lines = []
for name in MASKS:
    path = f"{DEST}/{name}"
    tex = unreal.EditorAssetLibrary.load_asset(path)
    if tex is None:
        lines.append(f"FAIL {name}: load_asset returned None")
        continue
    try:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
        lines.append(f"OK {name} comp={tex.get_editor_property('compression_settings')} "
                     f"srgb={tex.get_editor_property('srgb')}")
    except Exception as exc:  # noqa: BLE001
        lines.append(f"ERROR {name}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFMaskSettings] " + " | ".join(lines))
