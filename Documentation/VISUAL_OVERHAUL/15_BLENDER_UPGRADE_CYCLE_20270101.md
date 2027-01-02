# Blender Environment Upgrade Cycle — 2027-01-01 13:15–13:40 IST

## Scope completed

1. **Blender mesh upgrades (`Art/Source/generate_assets.py` → 29/29 FBX)**
   - `SM_AlienTree`: denser layered crown — leaf cards increased from 11→13 per primary tip (sizes 1.18–1.88 m) and 5→7 per sub-branch (0.98–1.52 m), wider offsets for fuller canopy silhouette; 962 tris.
   - `SM_SpireTree`: taller/wider frond whorls — 8 tiers widened (9/9/8/8/7/7/6/6 fronds); 498 tris.
   - `SM_Shrub`: 4-tier rosette (11/9/7/5 fronds) for denser understory; 212 tris.
   - `SM_GrassTuft`: 10 crossed grass cards (was 7) for fuller ground cover; 40 tris.
   - `SM_FerriteCluster`: 16 hexagonal crystal shards (was 13) with taller 2.95 m hero spire and extra basal splinters; 912 tris.
   - `SM_Rock`: 6 noise-displaced basalt lobes (was 4); 1,920 tris.
   - `SM_RockOutcrop`: 8 stratified tiers (was 6); 2,560 tris.
   - `SM_HeroCrystalSpire`: 11 satellite crystal spires (was 7) around the 18.5 m monolith; 2,146 tris.

2. **Texture upgrades (`Art/Source/generate_textures.py`, `Art/Source/refine_regolith_normal.py`)**
   - Softened high-frequency terrain normal relief across all surface layers to eliminate the repeating pebble-dot lattice: `T_Regolith` strength 14→9.5 (+ periodic low-pass refine to 7.0), `T_Rock` 17→11.5, `T_Moss` 13→9.5, `T_DampSoil` 14→9.5, `T_Crystal` 3.5→2.6.
   - Denser `T_Leaf_CL` foliage atlas: branchlet pairs increased (10/9/9/7/7/5 → 14/13/13/10/10/8), raising alpha coverage 59.2% → 64.3%.
   - All 25 PBR/foliage textures regenerated cleanly (exit 0).

3. **Material tuning (`Tools/world-generator/make_landing_basin.py`)**
   - `M_Crystal_Tex`: warm amber-gold tint `(0.98, 0.70, 0.34)`, specular 0.72, roughness 0.14, restrained emissive 0.14.
   - Foliage materials (`M_Leaf_Tex` / `M_Frond_Tex` / `M_Grass_Tex`): deeper green tints `(0.42, 0.74, 0.46)` / `(0.40, 0.72, 0.44)` / `(0.44, 0.76, 0.45)` and lower roughness (0.48–0.50) for fresher, slightly damp leaf response.
   - `M_Bark_Tex`: slightly lower roughness (0.82) and warm bark tint `(0.80, 0.78, 0.74)`.
   - All generated materials retain `used_with_instanced_static_meshes=True`.

## Build / cook / capture evidence

- **Blender**: `29 assets written to C:\Users\shubh\game\Art\Source\fbx` (exit 0).
- **UE5 import**: `29 meshes imported, 0 failed, 25/25 textures`, `IMPORT_EXIT=0`.
- **UE5 map/material rebuild**: `LF_LEVEL_OK saved=True`, `MAP_EXIT=0`, `Success - 0 error(s)`.
- **UE5 Windows cook**: `Cooked packages 603 Packages Remain 0 Total 603`, `COOK_EXIT=0`, `Success - 0 error(s), 0 warning(s)`.
- **LFART 13-shot capture**: all 13 shots written, 0 `missing bUsedWithInstancedStaticMeshes`/`Default Material` warnings (`gallery/14_blender_upgrade_20270101_1334/`).
- **LFQA 20-shot capture**: all 20 shots written (`LF_PERF`: avg 8.48 ms / 117.9 FPS, p50 7.59 ms, p95 10.99 ms, draw calls 360, primitives 784,849, texture memory 287.2 MB, process memory 1453 MB; `gallery/15_blender_lfqa_20270101_1340/`).

## Measured palette shift (LFQA day shots, PIL)

| Shot | Before (prev cycle) | After Blender upgrade |
|---|---|---|
| LFQA_01_spawn_ground | luma 126.4 / warm −1.5 | luma 126.6 / warm −1.6 (stable, cool daylight preserved) |
| LFQA_02_basin_wide | luma 125.3 / warm +13.2 | luma 125.4 / warm +12.8, sky (153,157,148) |
| LFQA_03_ferrite_close | luma 124.2 / warm +21.4 | luma 124.7 / warm +21.5, saturation 0.22 (clean slate/regolith) |
| LFQA_04_scenery_line | luma 121.1 / warm +25.4 | luma 120.7 / warm +25.2, deeper green base (99,82,54) |
| LFQA_05_from_range | luma 114.0 / warm +21.4 | luma 114.0 / warm +21.1 |

LFART checks: `ART_01_spawn_morning` luma 128.7 / sat 0.39 / bottom green (96,124,63); `ART_03_crystal_close` luma 70.2 / 66.6% shadow (improved crystal contrast); `ART_08_crystal_night` luma 22.8 / sat 0.60; `ART_12_hero_crystal_spire` sat 0.63 / bright 18.1%. High-frequency foliage/ground detail energy ranges 10.2–15.5 across the LFART views.

## Remaining / constraints

- All visual assets remain procedural (no third-party licensed packs); reaching full AAA photorealistic parity needs authored high-resolution scan/studio textures, skeletal character/creature animation, and prefab set-dressing.
- A separate `UnrealEditor-Cmd -run=Cook` process from another lane was active during verification; not interfered with beyond normal sequential waits.
- Blender GUI session (PID 53936) was connected via `blender_blender` MCP; headless Blender 5.3.1 was used for reproducible batch FBX export so the pipeline stays reproducible from source.
