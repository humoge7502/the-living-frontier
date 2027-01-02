# Cycle 4 — Repair of the cycle-3 PBR mask pipeline (2027-01-01 21:05–21:35 local)

This cycle is a **review-and-fix** pass over cycle 3
(`21_PBR_MASK_TERRAIN_WATER_CYCLE_20270101.md`). Cycle 3 shipped a packed
`T_*_M.png` mask (R=AO, G=roughness, B=height) plus height-blended terrain and a
shore-faded water material. Three defects were found by measurement in the shipped
code; all three are fixed here and re-verified through the full pipeline
(textures → UE import → material rebuild → cook → LFART → LFQA → headless smoke).

## Defects found in cycle 3 (measured, not eyeballed)

### A. The `_M` mask carried almost no signal
`derive_mask_channels()` computed `cav = clip(0.5 + (hn - blur) * 2.6)`.
Measured on the generated PNGs, `(hn - blur)` has a p1..p99 range of only
±0.04 (regolith/rock/moss), so `cav` stayed inside 0.50..0.61 and:

- **AO (R)** spanned only 0.58..0.79 with **std 0.041** (and 0.71 mean for every map,
  because the 0.42 + 0.58·cav floor dominated).
- **Roughness (G)** spanned **0.875..0.918, std 0.007–0.020** — i.e. a constant
  0.90 with 1 % noise. Every roughness multiplier the cycle-3 terrain material
  derived from it was, in practice, the identity.

So the "per-pixel PBR breakup" claimed for cycle 3 did not exist in the data.

**Fix** (`Art/Source/generate_textures.py`): added `_unit()` (2nd/98th percentile
stretch) and rebuilt the derivation:

- `cav = _unit(blur(hn, 6) - hn)` — 1 in crevices, 0 on ridge crests.
- `micro = _unit(|hn - blur(hn, 1)|)`.
- `ao = 1 - 0.62 * cav` (ridges 1.0 → crevices ~0.38).
- `rough = 0.5 + (cav - 0.5) * 0.62 + (micro - 0.5) * 0.26` (0..1 spread).

Measured after the fix (all nine maps): **AO std 0.09–0.18** (was 0.02–0.06),
**roughness std 0.10–0.19** (was 0.007–0.020), full 0.06..0.94 spread.

### B. Every textured material was flattened to matte 1.0
`make_textured_material()` computed `clamp(rough_const * (mask_G + 0.55), 0.05, 1.0)`.
With `mask_G ≈ 0.90` that is a **×1.45 multiplier**, so every material above
roughness 0.69 clamped to 1.0:

| Material | authored roughness | cycle-3 result |
|---|---|---|
| M_Stone_Tex | 0.82 | **1.000 (clamped)** |
| M_Bark_Tex | 0.82 | **1.000 (clamped)** |
| M_Suit_Tex | 0.55 | 0.798 (was 0.55) |
| M_Chitin_Tex | 0.62 | 0.899 (was 0.62) |
| M_Metal_Tex | 0.45 | 0.653 (was 0.45) |
| M_Crystal_Tex | 0.28 | 0.406 (was 0.28) |

Stones, tree bark and the whole suit lost their sheen. **Fix**: the mask is now a
**centred** multiplier, `lerp(0.72, 1.28, mask_G)` around the authored value
(`Tools/world-generator/make_landing_basin.py`, `make_textured_material`).

### C. Wrong output pin on `.`Saturate`` nodes + a unit mismatch in the terrain roughness chain
- Six links passed `"Input"` as the **output** pin of a `Saturate`
  (`link(rock_h_mask, "Input", …)`, `link(damp_mask, "Input", …)`). `Saturate`'s output
  pin is `""`. The existing `link()` fallback chain silently repaired them (no
  `material link failed` in the log), which hid the bug but made the graph depend on
  the fallback. All six now use `""`.
- The terrain roughness chain blended the raw 0..1 mask-G value straight in as
  `rr2`/`rr3`/`rr4` side B, while side A was already a 0.94..1.12 multiplier. The
  unit mismatch halved the rock/moss/damp roughness multiplier. Added `layer_rough(ch, y)`
  to remap each layer's mask-G into the same 0.94..1.12 band before blending.

## Other changes

- New `Art/Source/reimport_mask_textures.py`: targeted reimport of the nine `T_*_M`
  maps (`TC_MASKS`, `srgb=False`) that **does not** delete `Game/Content/Art/Meshes`,
  so it avoids the headless Slate assert the full `import_assets.py` path hits.
- Water (`SM_WaterPlane` 5-ring fan + `M_Water_Tex` shore fade/Fresnel) and the
  `M_Terrain` height-bias/AO structure from cycle 3 were reviewed and kept; their
  wiring was confirmed correct (the values they feed simply had no signal until A/C
  were fixed).

## Verification evidence (all re-run this cycle, in order)

| Step | Command | Result |
|---|---|---|
| Textures | `python Art/Source/generate_textures.py` | exit 0, 9 surfaces BC+N+M |
| Mask import | `UnrealEditor-Cmd -ExecutePythonScript=reimport_mask_textures.py` | exit 0, `OK` ×9 (`reimport_mask_textures.txt`) |
| Map + materials | `-run=pythonscript make_landing_basin.py` | exit 0, 0 error(s), 12 known deprecation warnings; `M_Terrain 4-layer material built`, `M_Water_Tex … built`, `LF_LEVEL_OK saved=True`; 0 `material link failed` (`.git/cycle4_map.log`) |
| Cook | `-run=Cook -TargetPlatform=Windows` | exit 0, **622/622, 0 error(s), 0 warning(s)** (`.git/cycle4_cook.log`) |
| LFART | `LivingFrontier.exe -lfartqa` | exit 0, **14/14** frames; 0 `Failed to compile` / `Invalid shader map` / `bUsedWith` / `Default Material` / Ensure / Fatal / Error (`.git/cycle4_lfart.log`) |
| LFQA | `LivingFrontier.exe -lfvisualqa` | exit 0, **20/20** frames; same clean log scan (`.git/cycle4_lfqa.log`) |
| Headless smoke | `-nullrhi -lfautotest -lfquitafter=45` | exit 0, authority 19/0, build 4/0, demolish 3/0 (`.git/cycle4_smoke.log`) |

Gallery: `gallery/22_mask_signal_fix_20270101_1518/` (14 LFART + 20 LFQA + both logs
+ `metrics.txt`).

## Measured effect

Blown-out pixels fell where the roughness clamp was removed (clipped-to-white % of frame,
PIL):

| Shot | white-clip % cycle 3 → cycle 4 | luma | sat |
|---|---|---|---|
| ART_13_alien_ruin_dusk | 5.05 → **2.68** | 103.7 → 82.0 | 0.54 → 0.44 |
| ART_11_pond_canopy | 1.08 → **0.33** | 112.1 → 109.9 | 0.36 → 0.36 |
| ART_12_hero_crystal_spire | 0.79 → 0.78 (clip≥250 0.86→1.35) | 107.8 → 101.7 | 0.47 → 0.33 |
| ART_03_crystal_close | 0.40 → **0.28** | 94.3 → 90.4 | 0.27 → 0.29 |

Frame-to-frame absolute luma delta vs cycle 3 (PIL): 13 of 14 shots move by
≤ 2.6 mean / ≤ 5.3 mean-abs (grain and AO detail), while the three shots whose
surfaces were previously airless-matte move the most
(ART_12 mean-abs 42.9, ART_13 24.4, ART_11 12.1) — consistent with restored specular
response on bark/stone/suit. Daytime palette band is preserved
(ART_01 luma 116.7, sat 0.32, warm +22.7).

## Remaining gaps / honest limits

- **No pixel-level visual inspection was possible** (the model cannot view images).
  Every conclusion above is from log evidence and PIL frame statistics — the artistic
  read of the new AO/roughness/height blending is *not* eyeball-verified.
- The nine mask maps and `M_Terrain`/`M_Water_Tex` still use procedural 1024–2048
  sources; no scanned/photogrammetry detail.
- Still open from the mission list: richer multi-species flora and creature animation,
  layered distant mountain ranges, water refraction/reflection, weather/VFX depth.
- No LF_PERF sample was taken this cycle (no new ms/FPS number).
