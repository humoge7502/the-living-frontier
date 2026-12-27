"""Rebuild simple collision for the imported art meshes at their true scale.

Why this exists (KI-024 root cause, 2026-12-27):
    The FBX auto-generated convex collision for these meshes comes out 100x too large
    (the render mesh is correct, but the collision hull is scaled by the FBX unit
    factor). A tree's hull then spans ~+-10,000 cm, so every tree and rock is an
    invisible giant collider. A client joining after the blockout exists spawns at the
    PlayerStart (0,0,250), which is "encroached" by those hulls; the engine's
    FindTeleportSpot then pushes the pawn to Z~96,900 and it falls - KI-024.

Fix:
    Remove the bad convex collision and add a simple BOX collision element derived
    from the mesh's own render bounds (correct scale). Convex hulls are overkill for
    the rock/tree/workbench/crystal blockout kit.

Run headless:
    UnrealEditor-Cmd.exe "<repo>/Game/LivingFrontier.uproject" \
        -ExecutePythonScript="<repo>/Art/Source/fix_collision.py" -unattended -nop4 -nosplash -nullrhi
"""

import unreal

MESH_PATH = "/Game/Art/Meshes"
ASSETS = [
    "SM_Explorer",
    "SM_Grazer",
    "SM_Predator",
    "SM_FerriteCluster",
    "SM_Rock",
    "SM_AlienTree",
    "SM_Workbench",
]


def log(msg):
    unreal.log(f"[LFCollision] {msg}")


def main():
    lib = unreal.EditorStaticMeshLibrary
    for name in ASSETS:
        full = f"{MESH_PATH}/{name}.{name}"
        mesh = unreal.EditorAssetLibrary.load_asset(full)
        if mesh is None:
            log(f"MISSING {full}")
            continue
        before = lib.get_simple_collision_count(mesh)
        lib.remove_collisions(mesh)
        added = lib.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
        after = lib.get_simple_collision_count(mesh)
        saved = unreal.EditorAssetLibrary.save_asset(full, only_if_is_dirty=False)
        log(f"{name}: simple_collision {before} -> {after} (add returned {added}) saved={saved}")


if __name__ == "__main__":
    main()
