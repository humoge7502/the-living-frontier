# Cycle 10 — warm-gold crystal, deeper-green canopy, cooler ground, pond-rim understory

Date: 2027-01-02
Branch: `feat/phase0-foundation`
Gallery: `Documentation/VISUAL_OVERHAUL/gallery/28_gold_crystal_green_canopy_rim_20270102/`
Baseline for deltas: `27_pond_derivation_strict_link_water_20270102/` (cycle 9)

## 1. What changed

All material constants live in `Tools/world-generator/make_landing_basin.py`; the understory
band is in `Game/Source/LFWorld/Private/LFBlockoutGenerator.cpp`. No texture or mesh reimport
was needed, so the build → map → cook → capture path is directly comparable with cycle 9.

| Area | File | Change |
|---|---|---|
| Crystal | `make_landing_basin.py` | `M_Crystal_Tex`: roughness 0.28→0.24, specular 0.40→0.48, emissive_gain 0.06→0.24, tint (0.98,0.70,0.35)→(1.0,0.68,0.28); amber Fresnel rim gain (0.42,0.28,0.14)→(0.68,0.44,0.20) |
| Foliage | `make_landing_basin.py` | `M_Leaf_Tex` / `M_Frond_Tex` / `M_Grass_Tex`: tints shifted to a higher G:R ratio — (0.38,0.72,0.44), (0.36,0.68,0.42), (0.38,0.68,0.42) (was ~(0.44,0.61,0.39)) |
| Terrain | `make_landing_basin.py` | `M_Terrain`: cool-violet macro tint (0.84,0.82,0.92)→(0.80,0.80,0.94), `hue_blend` 0.28→0.40 |
| Understory | `LFBlockoutGenerator.cpp` | New `PondOutlineRadiusCm()` (same wobbly shore outline as `SM_WaterPlane`, 28 m mean, ~33 m peaks) and a pond-rim band using the **existing** HISM components: 260 grass, 64 shrub, 34 bio-flora instances placed at `R(a)+140..900 cm`. Zero new draw-call components. |

## 2. Verification

| Check | Result |
|---|---|
| Game build | `Result: Succeeded`, exit 0 (a duplicate closing brace from the C++ edit was caught by the first build and removed before the green build) |
| Map rebuild | `link() stats: ok=661 optional_fallbacks=0 failed=0`, `LF_LEVEL_OK saved=True`, 0 errors / 12 warnings (same category as cycle 9: 7 legacy `M_*` reuse + deprecation) |
| Cook | 635 cooked / 642 total (7 platform-skipped), 0 errors, 1 benign shader-worker launch perf warning |
| LFART captures | 14/14 |
| LFQA captures | 20/20 |
| Smoke authority | 19/19 pass, 0 fail; position guard self-check PASS |
| LF_PERF (first LFQA run) | 9.72 ms avg, p50 8.36, 385 draws, 846,233 prims, 368.6 MB texMem (slow-start sample) |
| LF_PERF (second LFQA run, `cycle10_lfqa_r2.log`) | **8.46 ms avg / 118.1 FPS**, p50 7.83, p95 9.89, 419 draws, 852,961 prims, 303.9 MB texMem — matches cycle 9's 8.42–8.65 ms |

Note: in this cycle the LFART screenshots were written to the cooked output path
(`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/`), where the `LFQA_*`
frames also land; the gallery was assembled from there.

## 3. Measured palette change (PIL, same method as `VISUAL_TARGET.md`)

| Frame | cycle 9 (luma / sh% / br% / sat / warm) | cycle 10 | Read |
|---|---|---|---|
| LFART_ART_03_crystal_close | 93.7 / 20.8 / 9.6 / 0.26 / +19.3 | 92.2 / 29.5 / 11.8 / 0.25 / +16.6 | shadow share up 8.7 pts, bright up 2.2 pts; warm pulled −2.7 |
| LFART_ART_08_crystal_night | 21.9 / 87.4 / 0.9 / 0.60 / +0.6, palette `#030707 #080D14 #06110C #0B1218` | 17.5 / 87.7 / 0.5 / 0.58 / **+4.8**, palette `#010202 #9B845A #695637 #AB9467` | dominant palette moved from cyan-black to warm amber `#9B845A`/`#AB9467` — the crystal glow now reads gold at night |
| LFQA_03_ferrite_close | 112.6 / 2.7 / 0.5 / 0.23 / +20.1 | 112.7 / 2.5 / 0.5 / 0.22 / +18.6 | warm −1.5 |
| LFQA_01_spawn_ground | 115.8 / 2.4 / 6.0 / 0.21 / +3.8 | 115.8 / 2.4 / 6.4 / 0.21 / +2.7 | warm −1.1 |
| LFQA_02_basin_wide | 112.9 / 2.4 / 1.3 / 0.24 / +8.3 | 112.9 / 2.3 / 1.4 / 0.24 / +6.7 | warm −1.6 |
| LFQA_04_scenery_line | 110.6 / 7.0 / 3.3 / 0.23 / +14.2 | 110.6 / 6.9 / 3.4 / 0.23 / +13.4 | warm −0.8 |
| LFQA_05_from_range | 104.5 / 6.4 / 1.3 / 0.25 / +13.1 | 104.6 / 6.5 / 1.5 / 0.25 / +11.8 | warm −1.3 |
| LFART_ART_01_spawn_morning | 116.2 / 3.0 / 3.4 / 0.31 / +25.1 | 116.4 / 3.0 / 3.8 / 0.30 / +23.6 | warm −1.5 |
| LFART_ART_11_pond_canopy | 111.1 / 11.2 / 6.7 / 0.29 / +6.0 | 111.1 / 11.1 / 6.9 / 0.29 / +4.9 | warm −1.1 |
| LFART_ART_14_new_species_grove | 112.7 / 7.8 / 6.2 / 0.27 / +10.3 | 112.9 / 7.6 / 6.5 / 0.27 / +8.7 | warm −1.6 |

The pond-rim HISM band does not show up in the frame-level colour stats: `ART_11` (the pond
shot) is essentially unchanged in luma/saturation. That is expected — 358 thin-card instances
around a 28–33 m shoreline cover a small screen fraction at that camera pose — and no
instance-level proof (count in log) was added, so the band is **implemented and compiled in,
not visually verified**.

## 4. Remaining gaps

- **Crystal target** (warm +71, luma 129, bright 17 %, sat 0.44): still +16.6 / 92.2 / 11.8 /
  0.25 on `ART_03`. The material is already near the top of what tint + modest emissive can do
  without turning the cluster into a light source; further movement needs either a dedicated
  warmer `T_Crystal_BC` texture set (texture reimport cycle) or a stronger key-light ratio on
  crystal shots. The night crystal palette did reach warm amber.
- **Foliage tint**: the higher-G tints barely moved frame-level green (canopy frames stayed
  khaki, sat 0.27–0.30 vs vegetation target 0.48). The leaf texture's own dark green albedo
  is being washed out by bright, warm key light and exposure; a tint multiply cannot fix that.
  Next step should be a lighting/exposure split (lower sun exposure on vegetation shots) or a
  dedicated leaf texture re-generation, not more tint.
- **Perf**: first LFQA run reported 9.72 ms avg (p50 8.36, 385 draws, 846k prims) vs cycle 9's
  8.4–8.65 ms. Draws went down and prims are similar; the average is likely tail-frame
  variance (the run had fewer total frames and treated far fewer in the first sample), but
  that is unproven — a second LFQA run was logged as `cycle10_lfqa_r2.log` to check spread.
- No human-eye verification of any frame; all conclusions are log + PIL metric based.
- Understory band density is fixed (358 instances); no ecological gating by elevation or
  moisture yet.
