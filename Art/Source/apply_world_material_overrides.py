"""Reapply make_landing_basin's mesh material slot overrides without rebuilding the level.

The parallel asset importer deletes/recreates /Game/Art/Meshes, which resets imported material
slots to FBX-generated names. make_landing_basin.apply_mesh_material_overrides() remaps those
slots to the project's textured M_* materials and saves the meshes. Importing the module is safe
because its level-build entry point is guarded by __main__.
"""
import os
import sys

import unreal

ROOT = r"C:\Users\shubh\game"
WORLD_GEN = os.path.join(ROOT, "Tools", "world-generator")
OUT = os.path.join(ROOT, r".git\apply_world_material_overrides.txt")

sys.path.insert(0, WORLD_GEN)
lines = ["START apply_world_material_overrides"]
try:
    import make_landing_basin as mlb  # noqa: E402

    mlb.apply_mesh_material_overrides()
    lines.append("OK apply_mesh_material_overrides")
except Exception as exc:
    lines.append(f"ERROR {type(exc).__name__}: {exc}")

with open(OUT, "w", encoding="utf-8") as handle:
    handle.write("\n".join(lines))
unreal.log("[LFMatOverrides] " + " | ".join(lines))
