"""Import the generated WAV set into the Unreal project as SoundWave assets.

Run headless:
    UnrealEditor-Cmd.exe "<repo>/Game/LivingFrontier.uproject" \
        -ExecutePythonScript="<repo>/Art/Source/import_audio.py" -unattended -nullrhi

Second half of the audio pipeline: generate_audio.py authors the WAVs, this
imports them into /Game/Audio. Re-running is safe: existing assets are replaced.
"""

import os
import unreal

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
WAV_DIR = os.path.join(SCRIPT_DIR, "wav")
DEST_PATH = "/Game/Audio"

ASSETS = [
    "S_ScanPing",
    "S_DiscoveryChime",
    "S_Denied",
    "S_Harvest",
    "S_Build",
    "S_Hurt",
    "S_Craft",
    "S_Footstep",
    "S_GrazerCall",
    "S_PredatorGrowl",
    "S_UI",
    "S_Music",
    "S_Ambience",
]

# The ambience drone and the music bed are authored to wrap seamlessly; only they should loop.
LOOPING = {"S_Ambience", "S_Music"}


def log(msg):
    unreal.log(f"[LFAudio] {msg}")


def main():
    tasks = []
    for name in ASSETS:
        src = os.path.join(WAV_DIR, name + ".wav")
        if not os.path.exists(src):
            log(f"ERROR missing source {src}")
            continue
        task = unreal.AssetImportTask()
        task.filename = src
        task.destination_path = DEST_PATH
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)

    if not tasks:
        log("ERROR nothing to import")
        return

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

    # UE 5.7's AssetImportTask exposes no `imported_asset_paths` property (reading it raises
    # "Failed to find property ... on AssetImportTask"), so verify through the asset registry
    # instead: the asset must exist in /Game/Audio after the import pass.
    imported = []
    for task in tasks:
        if unreal.EditorAssetLibrary.does_asset_exist(f"{DEST_PATH}/{task.destination_name}"):
            imported.append(task.destination_name)

    # Loop flag for the ambience (property names are guarded: a rename must not abort).
    for name in LOOPING:
        asset = unreal.load_asset(f"{DEST_PATH}/{name}")
        if not asset:
            log(f"WARN imported asset not found: {name}")
            continue
        try:
            asset.set_editor_property("looping", True)
            unreal.EditorAssetLibrary.save_asset(f"{DEST_PATH}/{name}")
            log(f"set looping on {name}")
        except Exception as exc:  # noqa: BLE001 - engine type mismatch, not a logic bug
            log(f"WARN could not set looping on {name}: {exc}")

    log(f"imported {len(imported)}/{len(tasks)} asset(s): {', '.join(imported)}")


if __name__ == "__main__":
    main()
