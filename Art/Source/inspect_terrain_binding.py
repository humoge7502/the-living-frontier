"""Read-only: what material does SM_BasinTerrain actually use, and is the custom
/Game/Materials/M_Terrain a complete graph referencing the terrain textures?
Writes .git/terrain_binding.txt. Does NOT modify assets.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\terrain_binding.txt"
L = []


def w(s=""):
    L.append(str(s))


def slot_material(mesh_path):
    lib = unreal.EditorAssetLibrary
    mesh = lib.load_asset(mesh_path)
    w(f"\n==== MESH {mesh_path} ====")
    if mesh is None:
        w("  MISSING")
        return
    try:
        mats = mesh.get_editor_property("static_materials")
        w(f"  material_slot_count={len(mats)}")
        for i, sm in enumerate(mats):
            try:
                mi = sm.get_editor_property("material_interface")
                slot_name = sm.get_editor_property("material_slot_name")
                w(f"  slot[{i}] name={slot_name} material={mi.get_path_name() if mi else 'None'}")
            except Exception as e:
                w(f"  slot[{i}] read error: {e}")
    except Exception as e:
        w(f"  static_materials read failed: {e}")

    # LOD / UV info
    try:
        lods = mesh.get_editor_property("static_mesh_render_data")
        w(f"  has_render_data={lods is not None}")
    except Exception:
        pass
    try:
        w(f"  num_lods={mesh.get_num_lods()}")
    except Exception:
        pass


def material_richness(path):
    lib = unreal.EditorAssetLibrary
    mel = unreal.MaterialEditingLibrary
    m = lib.load_asset(path)
    w(f"\n==== MATERIAL {path} ====")
    if m is None:
        w("  MISSING")
        return
    w(f"  class={m.get_class().get_name()}")
    try:
        n = mel.get_num_material_expressions(m)
        w(f"  expression_count={n}")
    except Exception as e:
        w(f"  get_num_material_expressions failed: {str(e)[:160]}")

    # Asset-registry dependencies (textures/material functions).
    try:
        ar = unreal.AssetRegistryHelpers.get_asset_registry()
        pkg = path.split(".")[0]
        opts = unreal.AssetRegistryDependencyOptions(
            include_soft_package_references=True,
            include_hard_package_references=True,
            include_searchable_names=False,
            include_hard_management_references=False,
            include_soft_management_references=False,
        )
        deps = ar.get_dependencies(pkg, opts) or []
        tex = [d for d in deps if "/Textures/" in d or d.endswith(("_BC", "_N", "_CL"))]
        mat = [d for d in deps if "/Materials/" in d or "/MaterialFunctions/" in d]
        w(f"  texture_deps ({len(tex)}):")
        for d in tex[:40]:
            w("     TEX " + d)
        w(f"  material_deps ({len(mat)}):")
        for d in mat[:40]:
            w("     MAT " + d)
    except Exception as e:
        w(f"  dependency scan failed: {str(e)[:200]}")


def main():
    slot_material("/Game/Art/Meshes/SM_BasinTerrain")
    material_richness("/Game/Materials/M_Terrain")
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(L))
    unreal.log(f"[LFBinding] wrote {OUT} ({len(L)} lines)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
