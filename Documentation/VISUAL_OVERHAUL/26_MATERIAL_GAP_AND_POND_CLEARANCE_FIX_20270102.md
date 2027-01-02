# Cycle 6 — Material-slot gap fix, moss caps, pond-clearance fix (2027-01-02)

Review pass on `23_LAYERED_MOUNTAINS_WATER_POLISH_CYCLE_20270101.md`. The prior
cycle's layered `SM_DistantMountains`, water shader, metallic path and trim
materials are carried over unchanged; this cycle fixes **three concrete defects**
that a skeptical re-audit found in the resulting assets.

## 1. Grey default-material meshes (root cause found + fixed)

`override_mesh_materials()` matched a mesh's existing material slot only by
`material_interface.get_name()`. After `import_assets.py` recreates the mesh
assets, the freshly imported slots carry the **authored slot name**
(`material_slot_name`) but an **empty** `material_interface` (the FBX's generated
`.M_<Name>` material instance was not recreated). Every such slot silently
skipped the override, so the following meshes rendered with the engine default
grey material:

- `SM_Explorer` — 1 of 3 slots mapped (visor only). Suit + under-suit were **null**.
- `SM_Workbench` — 1 of 2 (body null).
- `SM_VendorTerminal` — 2 of 3 (body null).
- `SM_HabitatPod` — 3 of 4 (hull null).
- `SM_AetherBeacon` — 2 of 3 (hull null).

Fix: `override_mesh_materials()` now falls back to
`static_material.material_slot_name` when `material_interface` is null. Verified in
the rebuild log (`.git/cycle7_map.log`):

| Mesh | before | after |
|---|---|---|
| SM_Explorer | 1 slot | **3 slots** → `M_Suit_Tex`, `M_Suit_Dark_Tex`, `M_Trim_Amber_Soft_Tex` |
| SM_Workbench | 1 | **2** → `M_Metal_Tex`, `M_Trim_Amber_Tex` |
| SM_VendorTerminal | 2 | **3** → `M_Metal_Tex`, `M_Trim_Cyan_Tex`, `M_Trim_Amber_Tex` |
| SM_HabitatPod | 3 | **4** → `M_Metal_Tex`, `M_Trim_Dark_Tex`, `M_Trim_Amber_Soft_Tex`, `M_Trim_Cyan_Tex` |
| SM_AetherBeacon | 2 | **3** → `M_Metal_Tex`, `M_Trim_Dark_Tex`, `M_Trim_Cyan_Tex` |

This was the difference between the cycle-5 report's "trim wired" claim and
reality: the *trim* slots had been overridden, but the **body/hull/suit** slots —
the bulk of every gameplay mesh surface — were still default grey.

## 2. Moss slots pointing at bare FBX placeholders → new `M_Moss_Tex`

`SM_ShoreRocks` (`M_Shore_Moss`), `SM_HangingVineArch` (`M_Arch_Moss`),
`SM_FallenLog` (`M_FallenLog_Moss`) and `SM_FallenBranch` (`M_Branch_Moss`) had
their moss material slot bound to an imported FBX placeholder
`MaterialInstanceConstant` (parent = `FBXLegacyPhongSurfaceMaterial`, i.e. the
stock checker grey), or to `M_Bark_Tex` for the branch. The moss caps therefore
read as untextured grey on the pond shoreline and in the canopy shot.

Fix: new `M_Moss_Tex` built from the already-imported `T_Moss_BC` / `T_Moss_N` /
`T_Moss_M` PBR set (`roughness 0.74`, `specular 0.30`, tint `(0.62,0.78,0.52)`),
and all four moss slots now map to it. Log: `SM_ShoreRocks: 2 slot(s)` (was 1),
`SM_HangingVineArch: 3` (was 2), `SM_FallenLog: 3` (was 2), `SM_FallenBranch: 3`
(was 2).

## 3. New-species placements were inside the water / at the shoreline

The prior cycle claimed "all ≥ 2600 cm from the pond". Clearance was measured
against a **26 m circle**, but the `SM_WaterPlane` outline is
`R = 28 m · (1 + 0.12 sin(3a+0.4) + 0.07 cos(5a−0.9))` — it reaches ~33 m at some
bearings. Re-checked every authored species actor against the *actual* outline:

| Actor | old margin vs water edge | result |
|---|---|---|
| `LF_FernTree_PondApproach` | **−1481 cm** | tree growing out of the lake |
| `LF_FallenBranch_PondApproach` | **−1066 cm** | branch floating in the lake |
| `LF_AlienTreeB_PondApproach` | **−1039 cm** | tree in the lake |
| `LF_FernTree_PondNE` | **−619 cm** | tree in the lake |
| `LF_FallenBranch_PondNorth` | **−240 cm** | branch in the lake |
| `LF_AlienTreeB_PondE` | +6 cm | standing in the shallows |
| `LF_AlienTreeB_PondW` | +230 cm | shallows |
| `LF_FernTree_PondEast` | +350 cm | shallows |

Fix: all eight were re-projected radially to **+900 cm outside the real water
edge**, verified on the flat `Z = 0` playable floor (pond-hollow depth formula
re-run: all `terrZ = 0.0 cm`) and ≥ 5200 cm from the spawn pad. No gameplay
coordinates, HISM lists, collision or `LFBlockoutGenerator` spawn points touched.

## Verification (all re-run from source, in order)

| Step | Result |
|---|---|
| `make_landing_basin.py` | exit 0, `LF_LEVEL_OK saved=True`, `46 actors`, 0 `material link failed`, 0 `LFEnv ERROR` (`.git/cycle7_map.log`) |
| Cook Windows | exit 0, **641/641 packages, 0 error(s), 0 warning(s)** (`.git/cycle7_cook.log`) |
| `-lfartqa` | exit 0, **14/14** frames, 0 `Failed to compile` / `Invalid shader` / `Default Material` / `Ensure` / `Fatal` (`.git/cycle7_lfart.log`) |
| `-lfvisualqa` | exit 0, **20/20** frames, same clean scan (`.git/cycle7_lfqa.log`) |
| `-nullrhi -lfautotest -lfquitafter=45` | exit 0, **authority 19 passed / 0 failed**, build 4/0, demolish 3/0, `12 discovery sites`, `LFDayCycle active (sun=yes fog=yes sky=yes stars=yes rain=yes)` (`.git/cycle7_smoke.log`) |

**`LF_PERF`** (LFQA): `frames=7891 avg=8.88ms p50=8.14 p95=12.16 avgFps=112.6 |
drawCallsMax=425 primsMax=852689 | texMem=303.9MB | procMemUsed=1438MB peak=1440MB`.
Cycle-5 reference: 8.73 ms / 114.5 FPS / 418 / 841k / 306.3 MB. The extra textured
surfaces cost ~0.15 ms and ~8k primitives — no regression beyond noise.

Gallery: `gallery/25_material_gap_fix_20270102/` (14 LFART + 20 LFQA + `metrics.txt`
+ 5 logs). Intermediate archive `gallery/24_material_slot_fix_20270101/` holds the
run made before the moss + pond-clearance fixes.

## Measured frame deltas (cycle 5 → cycle 7, `metrics.txt`)

The two frames that show the changed assets most:

| Shot | cycle 5 | cycle 7 |
|---|---|---|
| ART_11_pond_canopy | luma 109.5, sh% 14.2, br% 5.6, warm +12.1 | luma **108.2**, sh% **13.1**, br% **4.3**, warm **+13.0** |
| ART_14_new_species_grove | luma 108.9, sh% 13.4, br% 4.3, warm +16.7 | luma **108.6**, sh% **9.9**, br% **3.7**, warm **+18.2** |
| ART_02_basin_wide_golden | luma 85.8, sh% 32.8 | luma 85.8, sh% **32.6** |
| ART_07_range_sunset | luma 65.8, sh% 50.6 | luma **65.9**, sh% **50.5** |

- ART_11 (pond) got darker in the highlights (`br% 5.6 → 4.3`, `warm +12.1 → +13.0`)
  as the grey placeholder moss caps became properly shaded, damp-moss surfaces.
- ART_14 (new-species grove) lost shadow area (`sh% 13.4 → 9.9`) and warmed
  (`+16.7 → +18.2`) as the eight relocated/now-textured species moved off the
  water and onto the flat basin floor.

## Remaining gaps / honest limits

- **No pixel-level visual inspection was done** (the agent has no image viewer).
  All conclusions are from the rebuild logs, the asset-slot dump and PIL frame
  statistics — the artistic read of the moss caps and the relocated grove is inferred.
- `M_Water_Tex` still has **no SceneDepth refraction or planar reflection**; the
  shore fade is vertex colour only.
- Mask-driven metallic still derives from the roughness channel `G` (smooth = metal)
  rather than an authored metalness map.
- `M_Moss_Tex` is textured but does not yet use `M_Terrain`'s height-blended splat
  on the shoreline; the wet-to-dry transition is a flat material swap.
- Still open from the mission list: creature skeletal animation, weather VFX depth,
  scanned/real PBR source material, ray-traced/pathtraced lighting.
