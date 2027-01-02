# Cycle 8 (review-fixed) — Authored metalness, wet shoreline, weather & breathing WPO (2027-01-02)

Follow-up polish after cycle 7 (`26_MATERIAL_GAP_AND_POND_CLEARANCE_FIX_20270102.md`).
All four requested items are implemented. A review pass found four defects in the first
cycle-8 implementation (see §5); this document describes the corrected state and the
verification run on it. **No C++ was touched** — Game target was not rebuilt.

## 1. Authored metalness in packed mask channel B (non-terrain PBR sets)

`Art/Source/generate_textures.py`:
- `derive_mask_channels(height, rough_base=0.5, metalness=None)`: R = AO, G = roughness,
  B = height **or** authored metalness 0..1 when `metalness` is supplied.
  Terrain layers (Regolith / Rock / Moss / DampSoil) and **Bark** keep B = height;
  Metal / Suit / Chitin / Crystal pack authored metalness in B.
- `metalness_metal` (bare brushed alloy 0.12..0.96 with worn oxide),
  `metalness_suit` (~0.02 fabric + seam buckles to 0.87), `metalness_chitin` (0.04..0.24),
  `metalness_crystal` (0.05..0.30).
- Measured on the regenerated PNGs: T_Metal B mean **0.576** (0.18..0.96),
  T_Suit 0.078 (max 0.87), T_Chitin 0.202 (max 0.24), T_Crystal 0.266 (max 0.30),
  T_Bark **0.703 (height, unchanged packing)**, terrain masks B unchanged (height 0..1).

`Tools/world-generator/make_landing_basin.py`:
- `make_textured_material(..., mask_metal=False, height_bc=None)`: `mask_metal=True`
  connects mask **B** straight to `MP_METALLIC` and keeps the centred
  `lerp(0.72,1.28, mask_G)` roughness path. `height_bc=True` keeps height-based base-colour
  modulation for non-metal materials whose B is height (`M_WetRock_Tex`).
- `mask_metal=True` wired on `M_Metal_Tex`, `M_Suit_Tex`, `M_Suit_Dark_Tex`, `M_Chitin_Tex`,
  `M_Crystal_Tex`, `M_Trim_Amber_Tex`, `M_Trim_Amber_Soft_Tex`, `M_Trim_Cyan_Tex`,
  `M_Trim_Dark_Tex`. `M_Bark_Tex` stays on the height path (see §5-D).

## 2. Shore wetness + depth-faded water

- **`M_WetRock_Tex`** (new): T_Rock set, roughness 0.35, specular 0.62, wet tint
  `(0.56, 0.58, 0.62)`, `height_bc=True`. `SM_ShoreRocks` rock slot → `M_WetRock_Tex`
  (moss slot stays `M_Moss_Tex`).
- **`M_Terrain` pond wetness band**: world-space `WorldPosition.XY` → single-component
  ComponentMask R / G → `(w − (4500, 7800))²` → `saturate((dist² − 7,840,000) / 9,800,000)`
  → `1 − t` = wet mask (1 inside the 28 m water edge → 0 at 42 m). Wet mask darkens the final
  base colour toward `(0.52, 0.54, 0.52)` and lerps roughness down to **0.35**.
- **`M_Water_Tex`**: `saturate((SceneDepth − PixelDepth) / 70 cm)` × `vc.R` drives both the
  opacity (0.16..0.94) and the shallow/deep base-colour mix; Fresnel sheen unchanged.

## 3. Weather VFX depth (materials only)

- **`M_Dust_Tex`**: emissive 0.42, opacity 0.34, opacity pulse `0.58 + 0.42·sin(0.55·t)`
  (range 0.16..1.0, never negative — §5-B).
- **`M_Rain_Tex`**: emissive 0.68, opacity 0.62, UV-V leading-tip taper `0.60 + 0.40·v`.
- `LFRainFX` / `LFWindDust` C++ untouched (90 motes / 420 drops).

## 4. Character / creature breathing WPO (presentation only)

`_attach_breathing_wpo(mat, mel, amp, speed=1.35)`: world-space `sin(1.35·t)·0.5 + 0.5`
→ × `amp` → × height mask `saturate((WorldPosition.Z − ObjectPositionWS.Z) / 90 cm)`
→ × (0,0,1) → `MP_WORLD_POSITION_OFFSET`. Non-negative (never sinks), and the height mask
keeps feet/paws planted instead of lifting the whole mesh. Wired on `M_Suit_Tex` (0.75 cm),
`M_Suit_Dark_Tex` (0.55), `M_Chitin_Tex` (0.65).

## 5. Defects found in the first cycle-8 implementation and fixed here

| # | Input | Expected | Actual (before fix) | Root cause |
|---|---|---|---|---|
| A | Terrain pixel at pond rim, `dist² = 7.84e6 cm²` | wet mask ≈ 1.0 → dark, r 0.35 | `wet = 0` everywhere (no wet ring) | `LinearInterpolate` Alpha is not saturating: `Alpha = 7.84e6` → `A + (B−A)·Alpha ≈ 7.7e13` → Saturate 1 → OneMinus 0. Also chained ComponentMask(RG)→ComponentMask(R) and ComponentMask(G) from a 2-channel vector. |
| B | Pond pixel, `SceneDepth − PixelDepth = 5 cm` | depth fade 0.07 | depth fade 1.0 → `vc.R` shore fade destroyed, whole pond opaque | Same non-saturating lerp: raw cm into Alpha → hundreds → Saturate 1. |
| C | `M_Dust_Tex` at `sin = −1` | opacity ≥ 0 | base opacity multiplier `−0.68` (motes vanish half the period) | pulse was `0.16 + 0.84·sin` instead of `0.58 + 0.42·sin`. |
| D | `T_Bark_M` / `M_Bark_Tex` | bark keeps height-based crevice darkening | B channel constant 0.0 and `mask_metal=True` → no crevice darkening, no metallic gain | Bark is dielectric; repurposing B to a concrete 0 threw away the height signal. Reverted to AO/rough/height + `mask_metal=False`. |
| E | `M_Trim_Amber/Cyan/Dark_Tex` sampling the metalness-packed masks | metal parts read metallic | legacy G-derived metallic only, B ignored | `mask_metal` was not enabled on the trim materials. |

## 6. Verification chain (all re-run on the corrected content)

| Step | Result |
|---|---|
| `python Art/Source/generate_textures.py` | exit 0, 16 textures (`.git/cycle8f_gen_tex.log`); T_Bark_M B mean 0.703 (height restored) |
| Mask reimport (`reimport_one_mask_texture.py` `LF_IMPORT_NAME=T_Bark_M`) + `fix_mask_texture_settings.py` | asset saved; all 9 masks verified `comp=TC_MASKS srgb=False` (`.git/fix_mask_texture_settings.txt`). The one-per-process script exits 3 from the known headless Slate `CurrentApplication.IsValid()` assert *after* saving. |
| `make_landing_basin.py` | exit 0, 28 materials built, 27 mesh overrides, 0 `material link failed`, 0 `LFEnv WARN`, `LF_LEVEL_OK saved=True` — `.git/cycle8g_map.log` |
| Windows cook | exit 0, **642/642 packages, 0 error(s), 0 warning(s)** — `.git/cycle8g_cook.log` |
| `-lfartqa` | exit 0, **14/14** frames, 0 shader/compile/default-material/ensure/fatal lines — `.git/cycle8g_lfart.log` |
| `-lfvisualqa` | exit 0, **20/20** frames, same clean scan — `.git/cycle8g_lfqa.log` |
| `-nullrhi -lfautotest -lfquitafter=45` | exit 0, authority **19 passed / 0 failed**, build 4/0 (seq 2898), demolish 3/0, 12 discovery sites, rain/dust active — `.git/cycle8g_smoke.log` |

**`LF_PERF` (LFQA):** `frames=8960 avg=7.82 ms p50=7.41 p95=9.01 avgFps=127.9 |
drawCallsMax=413 primsMax=843765 | texMem=303.9 MB | procMem 1485 MB peak 1502 MB`.
Cycle 7 reference: 8.88 ms / 112.6 FPS / 425 / 852,689 / 303.9 MB → no regression.

**Frame deltas vs the first cycle-8 build** (mean abs luma difference, 14 art frames):
only the two pond frames moved materially — `LFART_ART_11_pond_canopy` 19.94 (luma 108.1 →
111.1), `LFART_ART_14_new_species_grove` 21.94 (108.5 → 112.7); every other art frame
differs by ≤ 1.9 (i.e. the fixes are localized to the pond shore, as intended). Full metrics
in `gallery/26_metalness_wet_shore_weather_20270102/metrics.txt`

## 7. Remaining gaps (honest)

- No pixel-level visual inspection was done (no image viewer in this harness): all visual
  conclusions are from logs, mask statistics and PIL frame metrics.
- `M_Water_Tex` still has no refraction or planar reflection; the depth fade affects opacity
  and base colour only.
- Whether authored metalness reads correctly as metal under Lumen is unverified visually.
- `M_Terrain`'s wet band is a hard-coded circle around `(4500, 7800)`, not a world mask; it
  would not follow a relocated pond.
- Rain/dust remain unlit ISM cards (no motion-vector streaks, splashes, or volumetric shafts).
- Character/creature animation stays procedural (C++ gait + ≤ 0.75 cm WPO breathing); no
  skeletal animation.
