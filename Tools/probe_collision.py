"""Inspect simple collision of the imported art meshes (KI-024 probe)."""

import unreal

OUT = r"C:\Users\shubh\game\Game\Saved\probe_collision.txt"


def out(msg):
    unreal.log(f"[LFCol] {msg}")
    try:
        with open(OUT, "a") as f:
            f.write(msg + "\n")
    except Exception as exc:
        unreal.log_error(f"[LFCol] file write failed: {exc}")


out("--- collision probe start ---")
for name in ["SM_AlienTree", "SM_Rock", "SM_Workbench", "SM_FerriteCluster", "SM_Explorer"]:
    try:
        mesh = unreal.EditorAssetLibrary.load_asset(f"/Game/Art/Meshes/{name}.{name}")
        out(f"{name}: mesh={mesh is not None}")
        if not mesh:
            continue
        bs = mesh.get_editor_property("body_setup")
        out(f"{name}: body_setup={bs is not None}")
        if not bs:
            continue
        agg = bs.get_editor_property("agg_geom")
        for field in ["box_elems", "convex_elems", "sphere_elems", "sphyl_elems"]:
            try:
                elems = agg.get_editor_property(field)
                out(f"{name}: {field}={len(elems)}")
                for i, el in enumerate(elems):
                    if field == "box_elems":
                        ext = el.get_editor_property("box_extent")
                        out(f"  box[{i}] extent=({ext.x:.2f},{ext.y:.2f},{ext.z:.2f})")
                    elif field == "convex_elems":
                        try:
                            verts = el.get_editor_property("vertex_data")
                            if verts and len(verts) > 0:
                                xs = [v.x for v in verts]
                                ys = [v.y for v in verts]
                                zs = [v.z for v in verts]
                                out(f"  convex[{i}] n={len(verts)} "
                                    f"x[{min(xs):.1f},{max(xs):.1f}] y[{min(ys):.1f},{max(ys):.1f}] z[{min(zs):.1f},{max(zs):.1f}]")
                            else:
                                out(f"  convex[{i}] empty vertex_data")
                        except Exception as exc2:
                            out(f"  convex[{i}] vertex inspect failed: {exc2}")
                    else:
                        out(f"  elem[{i}] {el}")
            except Exception as exc:
                out(f"{name}: {field} read failed: {exc}")
        # Is complex-as-simple collision enabled?
        try:
            out(f"{name}: collision_trace_flag={mesh.get_editor_property('body_setup').get_editor_property('collision_trace_flag')}")
        except Exception as exc:
            out(f"{name}: trace flag read failed: {exc}")
    except Exception as exc:
        out(f"{name}: ERROR {exc}")
out("--- collision probe end ---")
