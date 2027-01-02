"""Import one HUD icon or font selected by LF_HUD_NAME / LF_HUD_KIND.

One asset per editor process works around the headless AssetTools/Slate crash
that can occur after an import task. Writes .git/import_hud_<name>.txt.
"""
import os

import unreal

NAME = os.environ.get("LF_HUD_NAME", "").strip()
KIND = os.environ.get("LF_HUD_KIND", "icon").strip().lower()
ROOT = r"C:\Users\shubh\game"

if KIND == "font":
    source = os.path.join(ROOT, r"Art\Source\Fonts", NAME + ".ttf")
    destination = "/Game/UI/Fonts"
else:
    source = os.path.join(ROOT, r"Art\Source\ui_icons", NAME + ".png")
    destination = "/Game/Art/UI/Icons"

out = os.path.join(ROOT, ".git", f"import_hud_{NAME}.txt")
lines = [f"START {NAME} kind={KIND} src={source}"]

try:
    task = unreal.AssetImportTask()
    task.filename = source
    task.destination_path = destination
    task.destination_name = NAME
    task.automated = True
    task.replace_existing = True
    task.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    asset = unreal.EditorAssetLibrary.load_asset(f"{destination}/{NAME}")
    if asset is None:
        lines.append(f"FAIL {NAME}: asset not loaded")
    else:
        if KIND == "icon":
            try:
                asset.set_editor_property("srgb", True)
                asset.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
                asset.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            except Exception as exc:
                lines.append(f"WARN settings {NAME}: {exc}")
        try:
            unreal.EditorAssetLibrary.save_asset(f"{destination}/{NAME}", only_if_is_dirty=False)
        except Exception as exc:
            lines.append(f"WARN save {NAME}: {exc}")
        lines.append(f"OK {NAME} class={asset.get_class().get_name()}")
except Exception as exc:
    lines.append(f"ERROR {NAME}: {exc}")

with open(out, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFHudOne] " + " | ".join(lines))
