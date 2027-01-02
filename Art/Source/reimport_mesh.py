"""Reimport one FBX mesh from Art/Source/fbx into /Game/Art/Meshes.

LF_MESH_NAME e.g. SM_DistantMountains

Keeps the existing collision policy of Art/Source/import_assets.py:
  - SM_BasinTerrain -> complex-as-simple triangle collision, CPU access
  - NO_COLLISION_ASSETS -> no collision
  - everything else -> simple BOX collision rebuilt at true bounds (KI-024)
Writes .git/reimport_mesh_<name>.txt with OK/FAIL.
"""
import os

import unreal

NAME = os.environ.get("LF_MESH_NAME", "").strip()
SRC_DIR = r"C:\Users\shubh\game\Art\Source\fbx"
DEST = "/Game/Art/Meshes"
OUT = rf"C:\Users\shubh\game\.git\reimport_mesh_{NAME}.txt"

COMPLEX_COLLISION_ASSETS = {"SM_BasinTerrain"}
NO_COLLISION_ASSETS = {
    "SM_StarDome", "SM_DustMote", "SM_DistantMountains", "SM_GrassTuft", "SM_BioFlora",
    "SM_WaterPlane", "SM_RainStreak", "SM_HangingVineArch", "SM_ShoreRocks",
}

if not NAME:
    raise SystemExit("LF_MESH_NAME is required")

lines = [f"START {NAME}"]
try:
    src = os.path.join(SRC_DIR, NAME + ".fbx")
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = DEST
    task.destination_name = NAME
    task.automated = True
    task.replace_existing = True
    task.save = True

    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_textures = False
    options.import_materials = True
    options.import_as_skeletal = False
    task.options = options

    data = options.static_mesh_import_data
    for attr, val in (
        ("combine_meshes", True),
        ("generate_lightmap_uvs", NAME not in COMPLEX_COLLISION_ASSETS),
        ("auto_generate_collision", NAME not in COMPLEX_COLLISION_ASSETS),
        ("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE),
        ("import_uniform_scale", 1.0),
    ):
        if hasattr(data, attr):
            try:
                setattr(data, attr, val)
            except Exception as exc:  # noqa: BLE001
                lines.append(f"WARN {attr}: {exc}")

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.EditorAssetLibrary.load_asset(f"{DEST}/{NAME}")
    if mesh is None:
        lines.append(f"FAIL {NAME}: not loaded after import")
    else:
        lib = unreal.EditorStaticMeshLibrary
        if NAME in COMPLEX_COLLISION_ASSETS:
            lib.remove_collisions(mesh)
            try:
                mesh.set_editor_property("allow_cpu_access", True)
                body = mesh.get_editor_property("body_setup")
                if body is not None:
                    body.set_editor_property(
                        "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            except Exception as exc:  # noqa: BLE001
                lines.append(f"WARN terrain collision: {exc}")
        else:
            lib.remove_collisions(mesh)
            if NAME in NO_COLLISION_ASSETS:
                lines.append(f"collision EMPTY for {NAME} (NO_COLLISION_ASSETS)")
            else:
                lib.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
                lines.append(f"collision BOX for {NAME} simple={lib.get_simple_collision_count(mesh)}")
        bounds = mesh.get_bounding_box()
        lines.append(f"EXTENT x={bounds.max.x - bounds.min.x:.1f} y={bounds.max.y - bounds.min.y:.1f} z={bounds.max.z - bounds.min.z:.1f}")
        unreal.EditorAssetLibrary.save_asset(f"{DEST}/{NAME}", only_if_is_dirty=False)
        lines.append(f"OK {NAME}")
except Exception as exc:  # noqa: BLE001
    lines.append(f"ERROR {NAME}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFMeshImport] " + " | ".join(lines))
