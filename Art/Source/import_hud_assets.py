"""Import the original HUD line icons and OFL Rajdhani font into content.

Icons: Art/Source/ui_icons/T_Icon_*.png -> /Game/Art/UI/Icons
Fonts: Art/Source/Fonts/Rajdhani-*.ttf -> /Game/UI/Fonts

The headless commandlet can assert in Slate after import; verify uasset mtimes.
"""
import os
import unreal

ROOT = r"C:\Users\shubh\game"
ICON_SRC = os.path.join(ROOT, r"Art\Source\ui_icons")
FONT_SRC = os.path.join(ROOT, r"Art\Source\Fonts")
ICON_DEST = "/Game/Art/UI/Icons"
FONT_DEST = "/Game/UI/Fonts"
OUT = os.path.join(ROOT, r".git\import_hud_assets.txt")

ICON_NAMES = [
    "T_Icon_Health", "T_Icon_Stamina", "T_Icon_Ferrite", "T_Icon_Medkit",
    "T_Icon_Compass", "T_Icon_Objective", "T_Icon_Contract", "T_Icon_Credits",
    "T_Icon_Scanner", "T_Icon_Location",
]
FONT_NAMES = ["Rajdhani-Regular", "Rajdhani-Medium", "Rajdhani-SemiBold"]

lines = []
tools = unreal.AssetToolsHelpers.get_asset_tools()
tasks = []

for name in ICON_NAMES:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(ICON_SRC, name + ".png")
    task.destination_path = ICON_DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)

for name in FONT_NAMES:
    task = unreal.AssetImportTask()
    task.filename = os.path.join(FONT_SRC, name + ".ttf")
    task.destination_path = FONT_DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)

try:
    tools.import_asset_tasks(tasks)
    lines.append(f"IMPORT_BATCH submitted={len(tasks)}")
except Exception as exc:
    lines.append(f"IMPORT_BATCH_ERROR {exc}")

for name in ICON_NAMES:
    path = f"{ICON_DEST}/{name}"
    tex = unreal.EditorAssetLibrary.load_asset(path)
    if tex is None:
        lines.append(f"FAIL_ICON {name}")
        continue
    try:
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
        lines.append(f"OK_ICON {name}")
    except Exception as exc:
        lines.append(f"WARN_ICON {name}: {exc}")

for name in FONT_NAMES:
    path = f"{FONT_DEST}/{name}"
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        lines.append(f"FAIL_FONT {name}")
    else:
        lines.append(f"OK_FONT {name} class={asset.get_class().get_name()}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFHudAssets] " + " | ".join(lines))
