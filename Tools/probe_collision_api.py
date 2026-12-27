"""List EditorStaticMeshLibrary collision API and enum values (KI-024 probe)."""

import unreal

OUT = r"C:\Users\shubh\game\Game\Saved\probe_collision_api.txt"


def out(msg):
    unreal.log(f"[LFColApi] {msg}")
    try:
        with open(OUT, "a") as f:
            f.write(msg + "\n")
    except Exception as exc:
        unreal.log_error(f"[LFColApi] file write failed: {exc}")


out("--- api start ---")
out("EditorStaticMeshLibrary methods:")
for name in dir(unreal.EditorStaticMeshLibrary):
    if not name.startswith("_") and ("collision" in name.lower() or "convex" in name.lower()):
        out("  " + name)
try:
    out("ScriptingCollisionShapeType values: " + ", ".join([n for n in dir(unreal.ScriptingCollisionShapeType) if not n.startswith("_")]))
except Exception as exc:
    out(f"enum read failed: {exc}")
try:
    out("CollisionTraceFlag values: " + ", ".join([n for n in dir(unreal.CollisionTraceFlag) if not n.startswith("_")]))
except Exception as exc:
    out(f"trace flag enum read failed: {exc}")
try:
    out("KConvexElem attrs: " + ", ".join([n for n in dir(unreal.KConvexElem) if not n.startswith("_")]))
except Exception as exc:
    out(f"KConvexElem dir failed: {exc}")
out("--- api end ---")
