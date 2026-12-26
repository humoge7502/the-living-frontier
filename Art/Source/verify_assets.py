"""Verify the imported art assets are real, loadable static meshes.

Run headless:
    UnrealEditor-Cmd.exe "<repo>/Game/LivingFrontier.uproject" \
        -ExecutePythonScript="<repo>/Art/Source/verify_assets.py" -unattended -nop4 -nosplash -nullrhi

The importer reports `imported_object_paths`, which can name a material rather than the
mesh for multi-material FBX files. Code that loads these by path at runtime needs the
*static mesh* path, so this asserts each one resolves and reports its triangle count and
bounds. A non-zero exit means the C++ wiring would silently fall back to a primitive.
"""

import unreal

MESH_PATH = "/Game/Art/Meshes"
EXPECTED = [
    "SM_Explorer",
    "SM_Grazer",
    "SM_Predator",
    "SM_FerriteCluster",
    "SM_Rock",
    "SM_AlienTree",
    "SM_Workbench",
]


def log(msg):
    unreal.log(f"[LFVerify] {msg}")


def main():
    asset_tools = unreal.AssetRegistryHelpers.get_asset_registry()
    missing = []

    for name in EXPECTED:
        full = f"{MESH_PATH}/{name}.{name}"
        mesh = unreal.EditorAssetLibrary.load_asset(full)
        if mesh is None:
            log(f"MISSING {full}")
            missing.append(name)
            continue
        if not isinstance(mesh, unreal.StaticMesh):
            log(f"WRONG TYPE {full} -> {type(mesh).__name__}")
            missing.append(name)
            continue

        tris = mesh.get_num_triangles(0) if mesh.get_num_lods() > 0 else 0
        bounds = mesh.get_bounds()
        extent = bounds.box_extent
        log(
            f"OK {name}: lods={mesh.get_num_lods()} tris={tris} "
            f"extent=({extent.x:.1f},{extent.y:.1f},{extent.z:.1f})cm "
            f"materials={len(mesh.get_editor_property('static_materials'))}"
        )

    # Report anything else that landed in the folder, so stray material-as-mesh
    # imports are visible rather than silently counted as success.
    assets = asset_tools.get_assets_by_path(MESH_PATH, recursive=True)
    names = sorted(str(a.asset_name) for a in assets)
    log(f"folder contains {len(names)} assets: {', '.join(names)}")

    if missing:
        log(f"FAILED: {len(missing)} missing -> {', '.join(missing)}")
        return 1
    log(f"PASS: all {len(EXPECTED)} meshes load as StaticMesh")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
