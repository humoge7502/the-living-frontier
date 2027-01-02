# Cycle 5 — Layered distant ranges, upgraded water and material/trim polish (2027-01-01)

Follow-up to `22_MASK_SIGNAL_FIX_CYCLE_20270101.md`. This pass adds concrete
world/materials upgrades and re-runs the full pipeline from source (Blender → mesh
reimport → map rebuild → build → cook → LFART 14 → LFQA 20 → headless smoke).

## 1. Layered distant mountain ranges (`Art/Source/generate_assets.py`)

`build_distant_mountains()` was a single ring (r 460..1850 m). It is now a shared
`add_range()` helper producing **two overlapping ranges** in one `SM_DistantMountains`
mesh:

- **Outer horizon range**: r 460..1850 m, 144 azimuth segments × 14 radial rings,
  peak scale ×1.55 (peaks up to ~450 m), ridged noise at 420/240/110 m scales.
- **Inner foreground ridge**: r 520..1180 m, 120 × 10 rings, peak scale ×1.02,
  different noise offset (seed bias 37) so the two skylines are decorrelated.
- Both skirts drop to negative Z and overlap between 520..1180 m, so there are no
  horizon gaps where they intersect.
- Collision stays **off**: `SM_DistantMountains` is in `NO_COLLISION_ASSETS` in
  `Art/Source/import_assets.py`, and `reimport_mesh.py` (new) applies the same
  collision policy (verified: `collision EMPTY for SM_DistantMountains`).
- Reimported via the new single-mesh helper `Art/Source/reimport_mesh.py`
  (`.git/cycle5_meshreimport.log`, `.git/reimport_mesh_SM_DistantMountains.txt`):
  `OK`, mesh extent 3700 m × 3700 m × 622 m, no collision.
- Fog / aerial perspective uses the existing `SkyAtmosphere` aerial-perspective
  1.35 + `ExponentialHeightFog` cutoff 1900 m; the inner ridge now sits inside that
  haze band and the outer peaks recede behind it.

## 2. Water quality (`Tools/world-generator/make_landing_basin.py`)

`make_water_material()` (`M_Water_Tex`) reworked:

- **Depth-based base colour**: deep teal `(0.008, 0.042, 0.062)` at centre lerping to
  lighter green-teal shallows `(0.072, 0.205, 0.170)` toward the shore, driven by the
  5-ring `SM_WaterPlane` vertex-colour shore-fade (`vc.R`).
- **Shoreline fade**: opacity `lerp(0.16, 0.94, vc.R) + Fresnel × 0.52`, saturated —
  the outer rim now dissolves into the wet shore instead of a hard disc.
- **Stronger Fresnel**: exponent 2.4, base reflect 0.38 (was 2.8 / 0.32).
- **Animated caustic / ripple sparkle**: a time-offset panned sample of `T_Water_N`'s
  R channel high-passed around 0.5, scaled ×0.20 into a cool teal `(0.10, 0.34, 0.30)`
  additive term on the base colour so ripples glint without blowing out.
- Pond shore rocks (`LF_PondShore_00..09`, 10 wet moss-capped boulders) remain ringed
  around `LF_Pond`; new foliage clusters keep ≥ 2600 cm from pond centre so the
  waterline stays readable.

## 3. Flora / ecology richness (`make_landing_basin.py`)

`spawn_hero_landmarks()` `new_species` list extended from 14 to **21 authored
placements** of `SM_AlienTreeB`, `SM_FernTree`, `SM_FallenBranch`, adding the
West Grove, SouthEast, PondEast, NorthWest, PondNorth, SouthEast and SouthWest
clusters. All are ≥ 2600 cm from the pond centre and ≥ 1100 cm from the spawn pad,
and none of the gameplay meshes/HISM collision or `LFBlockoutGenerator` spawn
positions were changed (log: `46 actors`, smoke: `12 discovery sites`, pawn spawn at
Z=250 authority=1 local=1).

## 4. Character / creature / structure material polish (`make_landing_basin.py`)

- `make_textured_material()` gained a **mask-driven metallic** path: crests
  (low mask G = smooth) read more metallic, crevices read less, via
  `lerp(metallic×0.55, metallic×1.20, 1 - mask_G)` clamped — so `M_Metal_Tex`,
  `M_Chitin_Tex`, `M_Suit_Tex`, `M_Suit_Dark_Tex`, `M_Obsidian_Tex` now have real
  specular/metalness breakup from the cycle-4 mask maps (which have signal since the
  cycle-4 fix).
- **Trim / accent materials added** (masked-capable, emissive and metallic aware):
  `M_Trim_Amber_Tex`, `M_Trim_Amber_Soft_Tex`, `M_Trim_Cyan_Tex`,
  `M_Trim_Gland_Tex`, `M_Trim_Eye_Tex`, `M_Trim_Rune_Tex`, `M_Trim_Dark_Tex`,
  `M_Trim_Basalt_Tex`. `apply_mesh_material_overrides()` now wires the meshes'
  existing trim/status/visor/gland/eye/rune slots to them:
  - `SM_Explorer`: suit/dark + amber visor trim
  - `SM_Workbench`: metal body + amber trim strips
  - `SM_VendorTerminal`: metal body + cyan screen + amber trim
  - `SM_HabitatPod`: metal hull + dark trim + warm window + cyan status bar
  - `SM_AetherBeacon`: metal hull + dark trim + cyan energy core
  - `SM_Grazer`: chitin + dark belly + turquoise glow glands
  - `SM_Predator`: chitin plates/hide + crimson eyes
  - `SM_HeroCrystalSpire`: basalt collar + crystal + bright cyan inner core
  - `SM_AlienRuinArch`: stone + dark trim + rune seams

## 5. Concurrent-lane C++ (`LFBlockoutGenerator.cpp` / `LFDayCycle.cpp`)

The uncommitted edits compiled cleanly (build: `Target is up to date`,
`Result: Succeeded`, Game exe 2027-01-01 22:11:07, after both source timestamps).
Left untouched. Headless smoke confirms the new behavior is live:
`LFDayCycle active (sun=yes fog=yes sky=yes stars=yes rain=yes)`,
`LFBlockoutGenerator: ... ecological HISM scenery ... 12 discovery sites`,
`LFWindDust active: 90 motes`, `LFArtDirection: gameplay post grade volume created`.

## Verification (all re-run this cycle, in order)

| Step | Result |
|---|---|
| Blender mesh regeneration (`generate_assets.py`) | exit 0, **32/32 assets** written |
| Mask reimport / mesh reimport (`reimport_mesh.py` for `SM_DistantMountains`) | exit 0, `OK`, collision EMPTY, extent 3700×3700×622 m |
| Map + materials (`make_landing_basin.py`) | exit 0, `LF_LEVEL_OK saved=True`, `M_Water_Tex ... (shore fade + Fresnel + depth colour + caustic sparkle)`, `46 actors`, **0** `material link failed`, 0 `ERROR map build` (`.git/cycle5_map.log`) |
| Build Game (`build.ps1 -Target Game`) | exit 0, `Result: Succeeded` |
| Cook (`-run=Cook -TargetPlatform=Windows`) | exit 0, **640/640 packages, 0 error(s), 0 warning(s)** (`.git/cycle5_cook.log`) |
| LFART (`LivingFrontier.exe -lfartqa`) | exit 0, **14/14** frames; 0 `Failed to compile` / `Invalid shader map` / `Default Material` / `Ensure` / `Fatal error` (`.git/cycle5_lfart.log`) |
| LFQA (`-lfvisualqa`) | exit 0, **20/20** frames (re-run `cycle5_lfqa_r2.log`; the first run's last 3 shots were lost to a same-second overwrite, see gaps); same clean log scan |
| Headless smoke (`-nullrhi -lfautotest -lfquitafter=45`) | exit 0, **authority 19 passed / 0 failed**, build 4/0, demolish 3/0 (`.git/cycle5_smoke.log`) |

**`LF_PERF`** (LFQA run 2): `frames=8028 avg=8.73ms p50=8.38 p95=10.16 max=238.59
avgFps=114.5 | drawCallsMax=418 primsMax=841615 | texMem=306.3MB |
procMemUsed=1472MB peak=1491MB`.
Previous cycle-4 reference: avg 8.76 ms / 114.2 FPS / 404 draw / 837k prims /
303.5 MB. The extra ridge adds ~14 draw calls and ~4.6k primitives; frame time is
flat (8.73 vs 8.76 ms) — cost is negligible.

Gallery: `gallery/23_layered_mountains_water_polish_20270101/`
(14 LFART + 20 LFQA + `metrics.txt` + `map_cycle5.log`, `cook_cycle5.log`,
`lfart_cycle5.log`, `lfqa_cycle5.log`, `smoke_cycle5.log`).

## Measured effect (PIL frame statistics, `metrics.txt`)

Selected deltas cycle 4 → cycle 5:

| Shot | luma | shadow% | bright% | sat |
|---|---|---|---|---|
| ART_01_spawn_morning | 116.7 → 116.2 | 5.0 → 3.1 | 5.1 → 3.6 | 0.32 → 0.31 |
| ART_02_basin_wide_golden | 92.9 → **85.8** | 26.9 → 32.8 | **2.2 → 9.6** | 0.39 → 0.26 |
| ART_03_crystal_close | 90.4 → 93.6 | **38.0 → 21.0** | 9.7 → 9.7 | 0.28 → 0.26 |
| ART_04_scenery_line | 111.0 → 110.6 | 8.9 → 8.6 | 1.7 → 1.3 | 0.30 → 0.29 |
| ART_05_from_range | 111.7 → 112.5 | 3.8 → 3.6 | 0.6 → 0.8 | 0.27 → 0.27 |
| ART_06_basin_sunset | 46.4 → 46.5 | 71.9 → 70.4 | 1.8 → 0.9 | 0.26 → 0.26 |
| ART_07_range_sunset | 62.2 → **65.8** | 56.9 → 50.6 | 3.4 → 2.5 | 0.23 → 0.22 |
| ART_11_pond_canopy | 109.9 → 109.4 | 16.0 → 14.2 | 6.2 → 5.6 | 0.35 → 0.34 |
| ART_12_hero_crystal_spire | 101.8 → 101.8 | 28.5 → **21.1** | 12.1 → 9.9 | 0.33 → 0.29 |
| ART_13_alien_ruin_dusk | 82.0 → 84.0 | 48.1 → 46.1 | 11.3 → 11.1 | 0.44 → 0.41 |
| ART_14_new_species_grove | 109.8 → 108.9 | 16.3 → 13.4 | 5.0 → 4.3 | 0.35 → 0.34 |

- The **layered range** shows up as the widened dynamic range in the two range-wide
  shots (`ART_02` bright% 2.2→9.6, `ART_07` sunset lit-ridge luma 62.2→65.8 and
  shadow% 56.9→50.6) — the inner ridge catches light in front of the darker outer
  peaks.
- The **material / trim** pass moved `ART_03` (crystal close, shadow% 38→21) and
  `ART_12` (hero spire, shadow% 28.5→21.1) most, consistent with restored
  metallic/specular response and the new cyan core/runes catching the sun.

## Remaining gaps / honest limits

- **No pixel-level visual inspection was done** (the agent cannot view images) — the
  artistic read of the two-layer skyline, water caustic and new trim is from logs +
  PIL statistics only.
- `M_Water_Tex` uses vertex-colour shore fade only; **no scene-depth / refraction
  or planar reflection** (would need a `SceneColor`/`SceneDepth` pass, untested in
  this headless pipeline).
- The first LFQA run's `LFQA_18..20` frames were not archived (a same-second overwrite
  during the batch copy); the second run (`cycle5_lfqa_r2.log`) captured all 20 and
  is the archive source. This is a harness timing flake, not a game defect.
- Mask-driven **metallic** is derived from the roughness channel `G` (smooth = metal),
  not from a dedicated metalness map — a plausible heuristic, not physically authored.
- Still open from the mission list: creature skeletal animation, weather VFX depth,
  scanned/real PBR source material.
