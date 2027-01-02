"""Read-only terrain material introspection for UE 5.7.
Dumps MIC parameters + tries multiple expression-enumeration APIs.
Writes compact report to .git/matdump.txt. Does NOT modify assets.
"""
import unreal

OUT = r"C:\Users\shubh\game\.git\matdump.txt"
L = []


def w(s=""):
    L.append(str(s))


def pname(obj):
    for attr in ("parameter_name", "name"):
        try:
            v = getattr(obj, attr)
            if v:
                return str(v)
        except Exception:
            pass
    try:
        return str(obj.get_editor_property("parameter_info").get_editor_property("name"))
    except Exception:
        return "?"


def dump_mic_params(mat):
    for kind in ("scalar_parameter_values", "texture_parameter_values",
                 "vector_parameter_values", "static_parameters"):
        try:
            arr = mat.get_editor_property(kind)
        except Exception:
            continue
        if not arr:
            continue
        w(f"  -- {kind} ({len(arr)}) --")
        for item in arr:
            try:
                n = pname(item)
            except Exception:
                n = "?"
            val = ""
            for vp in ("parameter_value", "parameter_value_id"):
                try:
                    v = item.get_editor_property(vp)
                    if kind == "texture_parameter_values":
                        val = v.get_path_name() if v else "None"
                    else:
                        val = str(v)
                    break
                except Exception:
                    continue
            w(f"     {n} = {val}")


def try_expressions(mat):
    exprs = None
    routes = [
        ("expressions prop", lambda: mat.get_editor_property("expressions")),
        ("expressions attr", lambda: getattr(mat, "expressions")),
        ("expr_coll->exprs", lambda: mat.get_editor_property("expression_collection").get_editor_property("expressions")),
    ]
    for label, fn in routes:
        try:
            got = list(fn())
            if got:
                w(f"  expressions via {label}: {len(got)}")
                return got
        except Exception as e:
            w(f"  route {label} unavailable: {str(e)[:120]}")
    # MaterialEditingLibrary discovery
    try:
        names = [n for n in dir(unreal.MaterialEditingLibrary) if "expression" in n.lower()]
        w("  MaterialEditingLibrary expression APIs: " + ", ".join(names))
        for meth in ("get_material_selected_expressions",):
            if hasattr(unreal.MaterialEditingLibrary, meth):
                try:
                    got = list(getattr(unreal.MaterialEditingLibrary, meth)(mat))
                    if got:
                        w(f"  {meth}: {len(got)}")
                        return got
                except Exception as e:
                    w(f"  {meth} failed: {str(e)[:120]}")
    except Exception as e:
        w(f"  MEL discovery failed: {e}")
    return []


def dump_expr_summary(exprs):
    n_tex = n_uv = n_sp = 0
    for ex in exprs:
        cn = ex.get_class().get_name()
        try:
            if "TextureSample" in cn:
                n_tex += 1
                tex = None
                try:
                    tex = ex.get_editor_property("texture")
                except Exception:
                    pass
                w(f"  [Tex {n_tex}] {cn} tex={tex.get_path_name() if tex else 'None'}")
            elif "TextureCoordinate" in cn:
                n_uv += 1
                u = ex.get_editor_property("u_tiling")
                v = ex.get_editor_property("v_tiling")
                w(f"  [UV {n_uv}] U={u} V={v}")
            elif "ScalarParameter" in cn:
                n_sp += 1
                w(f"  [ScalarParam] {ex.get_editor_property('parameter_name')} = {ex.get_editor_property('default_value')}")
        except Exception as e:
            w(f"  <expr {cn} error: {str(e)[:100]}>")
    w(f"  SUMMARY tex={n_tex} uv={n_uv} scalarParams={n_sp} total={len(exprs)}")


def dump(path):
    lib = unreal.EditorAssetLibrary
    mat = lib.load_asset(path)
    w(f"\n==== {path} ====")
    if mat is None:
        w("  MISSING")
        return
    w(f"  class={mat.get_class().get_name()}")
    parent = None
    try:
        parent = mat.get_editor_property("parent")
        if parent:
            w(f"  parent={parent.get_path_name()}")
    except Exception:
        pass
    if "MaterialInstance" in mat.get_class().get_name():
        dump_mic_params(mat)
    exprs = try_expressions(mat)
    if exprs:
        dump_expr_summary(exprs)
    # If MIC has no own expressions, walk to parent master and dump it.
    if not exprs and parent is not None:
        w("  -> walking parent master")
        pe = try_expressions(parent)
        if pe:
            dump_expr_summary(pe)


def main():
    for p in ("/Game/Materials/M_Terrain", "/Game/Art/Meshes/M_Terrain"):
        dump(p)
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(L))
    unreal.log(f"[LFDump2] wrote {OUT} ({len(L)} lines)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
