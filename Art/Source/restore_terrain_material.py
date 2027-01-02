"""Revert SM_BasinTerrain slot 0 to the FBX-imported legacy-Phong MIC.

Use only if assign_terrain_material.py's custom /Game/Materials/M_Terrain looks wrong
after cook + visual QA. Headless:

    UnrealEditor-Cmd.exe Game/LivingFrontier.uproject -run=pythonscript ^
      -script=".../Art/Source/restore_terrain_material.py" -unattended -nop4 -nosplash -nullrhi
"""
import unreal

MESH = "/Game/Art/Meshes/SM_BasinTerrain"
# The pre-assignment slot material recorded in .git/terrain_assign.txt.
OLD = "/Game/Art/Meshes/M_Terrain"
OUT = r"C:\Users\shubh\game\.git\terrain_restore.txt"


def main():
    lib = unreal.EditorAssetLibrary
    mesh = lib.load_asset(MESH)
    old_mat = lib.load_asset(OLD)
    lines = []
    if mesh is None or old_mat is None:
        lines.append(f"ABORT mesh={mesh is not None} old={old_mat is not None}")
    else:
        mats = list(mesh.get_editor_property("static_materials"))
        slot = mats[0]
        before = slot.get_editor_property("material_interface")
        lines.append("before=" + (before.get_path_name() if before else "None"))
        slot.set_editor_property("material_interface", old_mat)
        mats[0] = slot
        mesh.set_editor_property("static_materials", mats)
        try:
            mesh.modify()
        except Exception:
            pass
        ok = lib.save_asset(MESH, only_if_is_dirty=False)
        mesh2 = lib.load_asset(MESH)
        after = list(mesh2.get_editor_property("static_materials"))[0].get_editor_property("material_interface")
        lines.append("after=" + (after.get_path_name() if after else "None"))
        lines.append(f"save={ok}")
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    unreal.log("[LFTerrainRestore] " + " | ".join(lines))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
