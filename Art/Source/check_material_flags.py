"""Read-only: report the ISM-usage flag + class of the instanced materials.
Writes a compact report to .git/matflag_check.txt so the huge UE log is not needed.
"""
import unreal

NAMES = [
    "/Game/Materials/M_Bark_Tex",
    "/Game/Materials/M_BioFlora_Cap_Tex",
    "/Game/Materials/M_Dust_Tex",
    "/Game/Materials/M_Frond_Tex",
    "/Game/Materials/M_Rain_Tex",
    "/Game/Materials/M_Leaf_Tex",
    "/Game/Materials/M_Grass_Tex",
    "/Game/Materials/M_Stone_Tex",
]
OUT = r"C:\Users\shubh\game\.git\matflag_check.txt"


def main():
    lib = unreal.EditorAssetLibrary
    lines = []
    for path in NAMES:
        mat = lib.load_asset(path)
        if mat is None:
            lines.append(f"{path}\tMISSING")
            continue
        cls = mat.get_class().get_name()
        val = "<no-prop>"
        for prop in ("used_with_instanced_static_meshes", "bUsedWithInstancedStaticMeshes"):
            try:
                val = str(bool(mat.get_editor_property(prop)))
                break
            except Exception:
                continue
        lines.append(f"{path}\tclass={cls}\tISM_flag={val}")

    # Broad scan: any master Material under /Game/Materials still missing the flag.
    try:
        for asset_path in lib.list_assets("/Game/Materials", recursive=True, include_folder=False):
            p = asset_path if isinstance(asset_path, str) else str(asset_path)
            m = lib.load_asset(p)
            if isinstance(m, unreal.Material):
                try:
                    if not bool(m.get_editor_property("used_with_instanced_static_meshes")):
                        lines.append(f"STILL_FALSE\t{p}")
                except Exception:
                    pass
    except Exception as exc:  # noqa: BLE001
        lines.append(f"scan-error: {exc}")

    with open(OUT, "w", encoding="utf-8") as handle:
        handle.write("\n".join(lines))
    unreal.log(f"[LFCheck] wrote {OUT} ({len(lines)} rows)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
