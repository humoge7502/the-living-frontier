# Visual QA - authored art reaching the packaged build

Date: 2026-12-26. Machine: i7-240H, 24 GB RAM, RTX 5050 Laptop 8 GB.

## What was built

- `Art/Source/generate_assets.py` - authors 7 meshes + 16 materials from Blender primitives (seed 20261226, deterministic).
- `Art/Source/import_assets.py` - imports the FBX set into `/Game/Art/Meshes` (static meshes, auto collision).
- `Art/Source/verify_assets.py` - asserts every mesh resolves as a StaticMesh and reports real bounds.
- `ALFVisualCapture` (`-lfvisualqa`) - flies 5 vantage points, writes PNGs, exits unattended.

## Defects found and fixed during this work

1. **Meshes were 100x too large.** First export applied `global_scale=100` on top of `apply_unit_scale`,
   which already converts metres to centimetres. `verify_assets.py` caught it: SM_Explorer measured
   189.7 m tall instead of 1.9 m. Fixed by setting `global_scale=1.0`.
2. **Authored art was absent from the packaged build.** Every actor silently fell back to a primitive.
   Cause: meshes are loaded by runtime string path in C++, so the cooker dependency graph never reached
   them. The packaged log showed `SkipPackage: /Game/Art/Meshes/SM_Explorer - does not exist on disk or
   in the loader`. Fixed by adding `/Game/Art/Meshes` to `DirectoriesToAlwaysCook`. This is the same
   failure mode previously hit with `/Game/Materials`.
3. **First capture frame was 98% black** (mean luma 1.9). Not a scene fault: auto-exposure starts black
   and ramps. Fixed with an 8 s startup delay before the first shot.

## Verification (packaged build, Dist/Windows)

Art load failures after the fix: **none** - no `Art/Meshes ... does not exist` lines in the log.

| Shot | mean luma | sd | dark % | distinct colours (4-bit) |
|---|---|---|---|---|
| 01_spawn_ground | 99.3 | 83.8 | 40.7 | 136 |
| 02_basin_wide | 124.1 | 75.2 | 26.1 | 137 |
| 03_ferrite_close | 145.3 | 58.8 | 13.4 | 89 |
| 04_scenery_line | 101.0 | 83.1 | 39.0 | 136 |
| 05_from_range | 107.6 | 79.5 | 34.6 | 109 |

Before the cook fix (same vantage points, primitives only): colour counts were 37-64 and shot 01 was
98.2% black. Colour diversity roughly doubled once the authored materials were actually present.

## Honest limitation

These numbers prove the frames are non-degenerate and that authored materials are in the render.
They do **not** prove the art looks good: the reviewing model cannot see images, so silhouette,
composition and material quality are still unjudged by a human. Screenshots are in
`Dist/Windows/LivingFrontier/Saved/Screenshots/Windows/`.
