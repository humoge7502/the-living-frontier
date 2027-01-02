# Visual Transformation Cycle — 2027-01-01 12:05–12:35 IST

## Scope completed

1. **Scalability config cleanup (`Game/Config/DefaultScalability.ini`)**
   - Removed non-`ECVF_Scalability` cvars (`r.ReflectionMethod=2/1`) from `[ReflectionQuality@0..3]` that caused the startup `ConfigUtilities.cpp:330` handled ensure (`Scalability.ini can only set ECVF_Scalability console variables ('r.ReflectionMethod'='1' is ignored)`) and commandlet exit 1.
   - Kept all scalability-valid cvars (`r.SSR.Quality`, `r.Lumen.Reflections.DownsampleFactor`, Lumen GI/ScreenProbeGather, VSM, VolumetricFog/Cloud, Foliage density, TSR `r.ScreenPercentage`).

2. **Terrain & material pipeline (`Tools/world-generator/make_landing_basin.py`, `Art/Source/generate_assets.py`)**
   - `M_Terrain`: switched from mesh UVs (which caused a diagonal seam and stretched wavy normal on `SM_BasinTerrain`) to world-aligned `MaterialExpressionWorldPosition.xy * 0.004` (10 m tile period); added a second lower-frequency normal sample (0.37× scale, 50/50 blend) per 4 layers to break normal tiling; sharpened moss splat mask (`vc.G * 1.35 - 0.18`, saturated) so moss/regolith transitions are not muddy; added subtle global cool-violet slate modulation (`(0.84, 0.82, 0.92)` at 28%) so large flat ochre regions have natural macro variation.
   - `SM_BasinTerrain`: UVs updated from 8 m to 2.5 m tile period in `generate_assets.py`; terrain vertex-colour moss weights increased slightly (`pond_moss 0.72 -> 0.80`, `grove_moss` thresholds `0.52..0.76 -> 0.46..0.70`).
   - All generated materials (`make_textured_material`, `make_material`, `M_Terrain`, `M_Water_Tex`, `M_Dust_Tex`, `M_Rain_Tex`) now set `used_with_instanced_static_meshes=True` at creation so future regenerations cannot regress the HISM default-material fallback (`missing bUsedWithInstancedStaticMeshes=True`).

3. **Crystals, rocks, vegetation (`Art/Source/generate_assets.py`, `Tools/world-generator/make_landing_basin.py`)**
   - `SM_FerriteCluster`: expanded from 11 to 13 hexagonal crystal shards (taller 2.85 m hero spire, wider satellite fan, 786 tris vs 468).
   - `M_Crystal_Tex`: shifted from neon violet `(0.48, 0.28, 0.98)` emissive 0.18 to sunlit warm amber-gold `(0.94, 0.68, 0.34)` emissive 0.10 (matches target `#C7925E..#F3DBA4`, restrained internal glow).
   - Foliage materials (`M_Leaf_Tex`, `M_Frond_Tex`, `M_Grass_Tex`) deepened toward natural dark-green canopy (`0.40, 0.70, 0.46` / `0.38, 0.68, 0.44` / `0.42, 0.72, 0.45`) with slightly lower roughness (`0.52`).
   - `M_DistantRock_Tex` shifted toward cool violet-grey haze (`0.62, 0.64, 0.78`).
   - `M_BioFlora_Cap_Tex` emissive reduced from 0.85 to 0.55.

4. **Lighting / post-processing (`Game/Source/LFWorld/Private/LFArtDirectionSubsystem.cpp`, `make_landing_basin.py`)**
   - Restored balanced filmic gameplay grade after an initial over-darkened test (`AutoExposureBias=0.20`, `WhiteTemp=6300`, `Bloom 0.58`, `AO 0.72 r220`, `FilmSlope 0.90`, `FilmToe 0.60`, `Saturation 1.06`, `Contrast 1.04`).
   - Sky/fog/sun/skylight kept at the verified baseline (`Sun 9.5`, `SkyLight 1.05`, `Fog 0.020 / falloff 0.16 / volumetric extinction 0.55`, `SkyAtmosphere ground_albedo (126,116,134)` slightly cool-violet, post bias +0.10).

## Build / cook / capture evidence

- **Blender**: `29 assets written to Art\Source\fbx` (exit 0, `SM_FerriteCluster` 786 tris, `SM_BasinTerrain` 115,200 tris).
- **UE5 import**: `29 meshes imported, 0 failed, 25/25 textures` (`IMPORT_EXIT=0`).
- **UE5 map/material rebuild**: `LF_LEVEL_OK saved=True` / `MAP_EXIT=0`, `Success - 0 error(s), 12 warning(s)` (`ag_map4.log`).
- **UE5 Windows cook**: `Cooked packages 603 Packages Remain 0 Total 603` / `COOK_EXIT=0`, `Success - 0 error(s)` (`ag_cook3.log`).
- **Game build**: `Result: Succeeded`, `LivingFrontier.exe` linked `2027-01-01 12:38:07` (exit 0).
- **LFART 13-shot capture**: all 13 shots written, no `missing bUsedWithInstancedStaticMeshes` warnings, no `Scalability.ini` ensures (archived at `Documentation/VISUAL_OVERHAUL/gallery/12_terrain_lighting_20270101_1221/`).
- **LFQA 20-shot capture**: all 20 shots written (`LF_PERF`: avg 8.74 ms / 114.4 FPS, p50 7.74 ms, p95 10.37 ms, drawCallsMax 354, primsMax 792,389, texMem 289.2 MB, procMem 1459 MB; archived at `Documentation/VISUAL_OVERHAUL/gallery/13_lfqa_terrain_20270101_1225/`).

## Measured palette shift (LFQA day shots, PIL)

| Shot | Before luma / sat / warm | After luma / sat / warm | Change |
|---|---:|---:|---|
| LFQA_01_spawn_ground | 126.5 / 0.25 / +13.2 | 126.4 / 0.24 / **-1.5** | warm ochre cast eliminated; cool daylight balance |
| LFQA_02_basin_wide | 123.9 / 0.27 / +23.2 | 125.3 / 0.25 / **+13.2** | horizon sky cooler (154,157,148), less muddy yellow |
| LFQA_03_ferrite_close | 123.2 / 0.26 / +28.8 | 124.2 / 0.22 / **+21.4** | lower saturation, desaturated slate ground |
| LFQA_04_scenery_line | 120.7 / 0.29 / +29.3 | 121.1 / 0.28 / **+25.4** | darker deep-green base foliage (`bot 100,82,54`) |
| LFQA_05_from_range | 112.5 / 0.30 / +29.7 | 114.0 / 0.28 / **+21.4** | cooler distance fog / sky (162,161,159) |

LFART time-of-day checks: `ART_01_spawn_morning` luma 128.4 / sat 0.39 / bottom green (96,123,63); `ART_06_basin_sunset` luma 27.0 / 88% shadow; `ART_08_crystal_night` luma 23.7 / sat 0.61 (crystal-led dark night preserved); `ART_12_hero_crystal_spire` sat 0.64 / cool cyan-blue spire read.

## Open / remaining

- The uploaded four reference images still set a stretch target (vegetation shadow mass / amber-gold crystal highlights in direct sun / rose rim accents); the terrain/material/crystal pass moved the palette toward the specs but full AAA parity requires higher-resolution authored textures, denser varied canopy meshes, and prefab set-dressing.
- Explored oddity: one invalid warm-tint edit (`const_a=True`) aborted the first rebuild and was fixed to float `1.0/0.0` (then removed since expression already had defaults); final rebuild is verified clean.
- No gameplay, networking, persistence, or server-authority code was modified in this cycle.
- A separate long-running cook process (`-run=Cook ... -nosound`) was observed running from another session/harness; not touched except waiting.
