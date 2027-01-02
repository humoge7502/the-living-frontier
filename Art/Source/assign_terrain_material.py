"""Assign the custom layered /Game/Materials/M_Terrain to SM_BasinTerrain slot 0.

Why: the FBX import creates /Game/Art/Meshes/M_Terrain as a legacy-Phong MIC and the
mesh slot points at it, so the hand-built 36-node world-aligned layered material in
/Game/Materials/M_Terrain was never used (terrain rendered as flat UV-tiled brown).

Reversible: the previous slot material path is written to .git/terrain_assign.txt and
can be restored with restore_terrain_material.py. Saves the mesh package only.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\terrain_assign.txt"
MESH = "/Game/Art/Meshes/SM_BasinTerrain"
CUSTOM = "/Game/Materials/M_Terrain"
L = []


def w(s=""):
    L.append(str(s))
    unreal.log("[LFTerrainAssign] " + str(s))


def main():
    lib = unreal.EditorAssetLibrary
    mel = unreal.MaterialEditingLibrary

    mesh = lib.load_asset(MESH)
    custom = lib.load_asset(CUSTOM)
    if mesh is None:
        w(f"ABORT: mesh missing {MESH}")
        _flush()
        return 1
    if custom is None:
        w(f"ABORT: custom material missing {CUSTOM}")
        _flush()
        return 1

    try:
        n_expr = mel.get_num_material_expressions(custom)
    except Exception:
        n_expr = -1
    w(f"custom material class={custom.get_class().get_name()} expressions={n_expr}")
    if n_expr >= 0 and n_expr < 8:
        w("ABORT: custom material looks empty; refusing to assign")
        _flush()
        return 1

    mats = list(mesh.get_editor_property("static_materials"))
    w(f"slot_count={len(mats)}")
    if not mats:
        w("ABORT: mesh has no material slots")
        _flush()
        return 1

    slot = mats[0]
    old = slot.get_editor_property("material_interface")
    old_path = old.get_path_name() if old else "None"
    w(f"old slot[0] material={old_path}")

    if old_path == CUSTOM + "." + CUSTOM.split("/")[-1]:
        w("already assigned; nothing to do")
        _flush()
        return 0

    slot.set_editor_property("material_interface", custom)
    mats[0] = slot
    mesh.set_editor_property("static_materials", mats)

    # Mark + save the mesh package.
    try:
        mesh.modify()
    except Exception:
        pass
    ok = lib.save_asset(MESH, only_if_is_dirty=False)
    w(f"save_asset({MESH}) -> {ok}")

    # Re-read to confirm persistence in this session.
    mesh2 = lib.load_asset(MESH)
    mats2 = list(mesh2.get_editor_property("static_materials"))
    now = mats2[0].get_editor_property("material_interface") if mats2 else None
    w(f"verify slot[0] now={now.get_path_name() if now else 'None'}")
    w(f"OLD_MATERIAL={old_path}")
    _flush()
    return 0


def _flush():
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(L))


if __name__ == "__main__":
    raise SystemExit(main())
