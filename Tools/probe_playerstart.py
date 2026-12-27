"""List LandingBasin map actors with class, location and bounds (KI-024 probe)."""

import unreal

OUT = r"C:\Users\shubh\game\Game\Saved\probe_playerstart.txt"


def out(msg):
    unreal.log(f"[LFPS] {msg}")
    try:
        with open(OUT, "a") as f:
            f.write(msg + "\n")
    except Exception as exc:
        unreal.log_error(f"[LFPS] file write failed: {exc}")


out("--- actor list start ---")
try:
    unreal.EditorLoadingAndSavingUtils.load_map("/Game/Maps/LandingBasin")
    actors = unreal.EditorLevelLibrary.get_all_level_actors()
    out(f"actor count {len(actors)}")
    for a in actors:
        loc = a.get_actor_location()
        origin, extent = a.get_actor_bounds(False)
        out(f"{a.get_name()} class={a.get_class().get_name()} label={a.get_actor_label()} "
            f"x={loc.x:.1f} y={loc.y:.1f} z={loc.z:.1f} "
            f"boundsOrigin=({origin.x:.1f},{origin.y:.1f},{origin.z:.1f}) "
            f"extent=({extent.x:.1f},{extent.y:.1f},{extent.z:.1f})")
except Exception as exc:
    out(f"ERROR {type(exc).__name__}: {exc}")
out("--- actor list end ---")
