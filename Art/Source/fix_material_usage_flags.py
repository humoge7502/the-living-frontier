"""Enable the material usage flags required by the HISM/instanced foliage pass.

Root cause (2026-12-31 visual QC, gallery/07_integrated_ui_20261231_2208 log):

    LogMaterial: Warning: Material /Game/Materials/M_Bark_Tex.M_Bark_Tex missing
    bUsedWithInstancedStaticMeshes=True! Default Material will be used in game.

The instanced foliage/rock conversion spawns these through (H)ISM. A material not
flagged for instanced static meshes is replaced by the engine DEFAULT MATERIAL at
runtime, so the instanced ferns / saplings / grass / rocks rendered as flat tan/grey
cards and dark silhouettes in daylight (night lighting masked it).

This is the persistent ASSET fix for the current materials. The material GENERATOR
that creates the M_*_Tex masters should set the same flag at creation time too,
otherwise a regenerate/reimport can regress it.

Headless run (close the editor / wait for any cook or import commandlet to finish):

    "C:/Users/shubh/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
      "C:/Users/shubh/game/Game/LivingFrontier.uproject" -run=pythonscript ^
      -script="C:/Users/shubh/game/Art/Source/fix_material_usage_flags.py" ^
      -unattended -nop4 -nosplash -nullrhi
"""

import unreal

# Exact materials named in the 2026-12-31 runtime warning log. Processed first so
# the fix does not depend on the directory-listing API shape across UE releases.
KNOWN = [
    "/Game/Materials/M_Bark_Tex",
    "/Game/Materials/M_Frond_Tex",
    "/Game/Materials/M_Leaf_Tex",
    "/Game/Materials/M_Grass_Tex",
    "/Game/Materials/M_Stone_Tex",
    "/Game/Materials/M_BioFlora_Cap_Tex",
    "/Game/Materials/M_Dust_Tex",
    "/Game/Materials/M_Rain_Tex",
]

# Best-effort extra coverage.
SCAN_ROOTS = ["/Game/Materials", "/Game/Art/Materials"]

FLAG_SNAKE = "used_with_instanced_static_meshes"
FLAG_RAW = "bUsedWithInstancedStaticMeshes"


def _read_flag(mat):
    for name in (FLAG_SNAKE, FLAG_RAW):
        try:
            return bool(mat.get_editor_property(name))
        except Exception:
            continue
    return None  # property unavailable


def _set_flag(mat):
    for name in (FLAG_SNAKE, FLAG_RAW):
        try:
            mat.set_editor_property(name, True)
            return True
        except Exception:
            continue
    return False


def fix_one(path, mel, lib):
    """Returns one of: 'fixed', 'already', 'missing', 'failed'."""
    mat = lib.load_asset(path)
    if mat is None:
        return "missing"
    # Material masters carry the usage flag; instances inherit from their parent.
    if not isinstance(mat, unreal.Material):
        return "already"
    current = _read_flag(mat)
    if current is True:
        return "already"
    if not _set_flag(mat):
        unreal.log_error(f"[LFMaterialFix] cannot set flag on {path}")
        return "failed"
    try:
        mel.recompile_material(mat)
    except Exception as exc:  # noqa: BLE001 - recompile is best-effort before save
        unreal.log_warning(f"[LFMaterialFix] recompile warning for {path}: {exc}")
    try:
        saved = lib.save_asset(path, only_if_is_dirty=False)
    except Exception as exc:  # noqa: BLE001
        unreal.log_error(f"[LFMaterialFix] save raised for {path}: {exc}")
        return "failed"
    if not saved:
        unreal.log_error(f"[LFMaterialFix] save returned false for {path}")
        return "failed"
    unreal.log(f"[LFMaterialFix] FIXED + saved {path}")
    return "fixed"


def scan_extra(mel, lib):
    extra = []
    for root in SCAN_ROOTS:
        try:
            if not lib.does_directory_exist(root):
                continue
            assets = lib.list_assets(root, recursive=True, include_folder=False)
        except Exception as exc:  # noqa: BLE001 - API drift must not kill the KNOWN pass
            unreal.log_warning(f"[LFMaterialFix] scan skipped {root}: {exc}")
            continue
        for item in assets or []:
            # list_assets may return package path strings or AssetData.
            path = item if isinstance(item, str) else getattr(item, "package_name", None)
            if path:
                extra.append(path)
    return extra


def main():
    mel = unreal.MaterialEditingLibrary
    lib = unreal.EditorAssetLibrary

    fixed, already, missing, failed = [], [], [], []

    # 1) Guaranteed set first.
    targets = list(KNOWN)

    # 2) Best-effort directory scan for any other material master.
    for path in scan_extra(mel, lib):
        if path not in targets:
            targets.append(path)

    for path in targets:
        result = fix_one(path, mel, lib)
        if result == "fixed":
            fixed.append(path)
        elif result == "already":
            already.append(path)
        elif result == "missing":
            missing.append(path)
        else:
            failed.append(path)

    unreal.log(
        f"[LFMaterialFix] done: {len(fixed)} fixed, {len(already)} already-ok, "
        f"{len(missing)} missing, {len(failed)} failed."
    )
    if missing:
        unreal.log_warning("[LFMaterialFix] missing assets: " + ", ".join(missing))
    if failed:
        unreal.log_warning("[LFMaterialFix] failed: " + ", ".join(failed))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
