# Cycle 11 — hero spire basalt collar, per-instance foliage variation

Date: 2027-01-02
Branch: `feat/phase0-foundation`
Gallery: `Documentation/VISUAL_OVERHAUL/gallery/29_spire_basalt_instanced_foliage_20270102/` (JPEG previews via LFS; raw PNGs stay local)
Baseline: `28_gold_crystal_green_canopy_rim_20270102/` (cycle 10)

## 1. What changed

Two concrete defects from the 2027-01-01 `vision_analyze` review (`Documentation/AUDITS/2027-01-01-visual-review-vision.md`) were closed:

| Defect | Fix | File |
|---|---|---|
| "Egg-shaped grey boulder embedded in the left mountain flank (landmark base)" — the smooth 5-lobe sphere collar of `SM_HeroCrystalSpire` | Rebuilt the basalt collar with the same angular stratified-basalt construction as `SM_Rock` / `SM_RockOutcrop`: horizontal strata banding, cleavage planes, stepped shelf ledges, flat top snap, 5 lobes with noisier footprint | `Art/Source/generate_assets.py` (`build_hero_crystal_spire`) |
| "Foliage: blob-like flat-shaded canopies, no per-instance variation" — every HISM instance read the same green | `make_textured_material(..., foliage_var=True)` now wires a `MaterialExpressionPerInstanceRandom` node into the masked foliage base colour: brightness multiplier 0.78–1.18 × a warm/cool hue lerp (1.16, 0.94, 0.76) at 0.45 alpha. Applied to `M_Leaf_Tex`, `M_Frond_Tex`, `M_Grass_Tex` | `Tools/world-generator/make_landing_basin.py` |

Supporting changes:
- Re-exported all 32 FBX from Blender 5.3.1 (`32 assets written`, exit 0) and re-imported `SM_HeroCrystalSpire` into `/Game/Art/Meshes`.
- Map/materials rebuilt: `link() stats: ok=691 optional_fallbacks=0 failed=0`, `LF_LEVEL_OK saved=True`, 0 errors / 12 warnings.
- Cooked: 635 cooked of 642 (7 platform-skipped), 0 errors, 1 benign shader-worker launch warning.
- Removed 12 stale `*.prespeck_bak` / `*.dotgrid_bak` texture backups from `Art/Source/textures` and the unused `Orbitron%5Bwght%5D.ttf` font file (no code reference; provenance listed only Rajdhani).
- Added gallery JPEGs (856 × 960×540 q84, 69.1 MB total; raw 1035.6 MB PNGs ignored) and routed `*.jpg`/`*.jpeg` through Git LFS via `.gitattributes`; added `Work/` to `.gitignore`.

## 2. Verification

| Check | Result |
|---|---|
| Blender export | `32 assets written`, exit 0 |
| Hero spire reimport | `Interchange import completed`, `Saving Package: /Game/Art/Meshes/SM_HeroCrystalSpire`, asset 171,150 bytes |
| Map rebuild | `link() stats: ok=691 optional_fallbacks=0 failed=0`, `LF_LEVEL_OK saved=True`, 0 errors |
| Cook | 635/642 packages, 0 errors |
| LFART capture | 14/14 (`LFArtCapture: done - 14 shot(s) requested`), no missing-material warnings |
| Backend suites | `node Tests/run_backend_suites.mjs`: 8/8 PASS, 0 failed |

Cycle 11 LFART metrics are within noise of cycle 10 (no palette regression):

| Frame | cycle 10 (luma / sh% / br% / sat / warm) | cycle 11 |
|---|---|---|
| ART_01_spawn_morning | 116.4 / 3.0 / 3.8 / 0.30 / +23.6 | 116.5 / 2.9 / 3.8 / 0.31 / +24.0 |
| ART_03_crystal_close | 92.2 / 29.5 / 11.8 / 0.25 / +16.6 | 91.9 / 29.7 / 11.8 / 0.25 / +17.0 |
| ART_08_crystal_night | 17.5 / 87.7 / 0.5 / 0.58 / +4.8 | 17.5 / 87.7 / 0.5 / 0.58 / +4.8 |
| ART_11_pond_canopy | 111.1 / 11.1 / 6.9 / 0.29 / +4.9 | 111.1 / 11.0 / 6.6 / 0.29 / +5.2 |
| ART_12_hero_crystal_spire | 101.8 / 22.2 / 11.2 / 0.30 / −30.2 | 101.8 / 21.9 / 11.0 / 0.30 / −30.3 |

The per-instance variation is a shader-node change verified by the build/compile link count (691 vs 661 in cycle 10) and by the absence of material warnings in the capture log — not by pixel statistics (a single camera frame cannot prove per-instance variance without a multi-instance diff).

## 3. Still open (tracked, not claimed complete)

From `Documentation/AUDITS/2026-12-31-visual-acceptance-checklist.md` and the 2027-01-01 vision review:
- Ground micro-detail (pebble/grain layer) and stronger detail normals — `M_Terrain` has the dual-scale normal + micro detail normal already; no new pebble layer added this cycle.
- "Office kiosk" workbench/vendor restyle — not addressed.
- No human/vision re-review of cycle 11 frames yet (vision backend was unavailable at time of writing).
- `LF_PERF` not re-measured in cycle 11 after the foliage material change (cycle 10 second run: 8.46 ms / 118.1 FPS).
