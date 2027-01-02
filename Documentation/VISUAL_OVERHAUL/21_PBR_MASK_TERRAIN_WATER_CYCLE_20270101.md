# Cycle 3 — PBR Mask Channels, Height-Blended Terrain & Shore-Faded Water (2027-01-01 19:00–20:45 local)

## What changed

1. **Packed PBR mask maps from height fields (`Art/Source/generate_textures.py`)**
   - Added `derive_mask_channels()` + `_box_blur_periodic()`: each `field_texture()` now writes a third
     texture `<name>_M.png` alongside `_BC` and `_N` with R = ambient occlusion (cavity-darkened from
     periodic box-blurred height), G = micro-roughness (base 0.90 ± cavity/micro relief), B = normalised
     height. Generated for Regolith, Rock (2048), Moss, DampSoil, Bark, Crystal, Suit, Metal, Chitin.
   - `Art/Source/import_assets.py`: added the 9 `_M` textures to `TEXTURES` (34 total now) and set
     `TC_MASKS` / `srgb=False` for `*_M` assets.

2. **Terrain material height/AO/roughness blending (`Tools/world-generator/make_landing_basin.py`)**
   - `M_Terrain` `tex_pair()` now samples each layer's `_M` map at detail + macro scale and returns
     per-channel (R=AO, G=roughness, B=height) blended values. (Single-channel pins on `TextureSample`
     are used because `ComponentMask.Input` connections fail from Python and broke the first cook —
     fixed before verification.)
   - Rock layer: rock splat alpha now biased by the rock layer's own height (`vc.R + 0.35 * height`),
     applied to base colour, normal blend, roughness and AO.
   - Moss layer: existing noise-band mask additionally biased by the moss height (`+0.55 * height`).
   - DampSoil layer: new height-biased damp mask (`vc.B + 0.40 * height`) on colour, normal, roughness, AO.
   - Roughness: per-layer mask-G multiplier (0.94..1.12) blended through the same splat chain and
     multiplied into the scalar layer roughness.
   - Ambient occlusion: vertex/AO chain blended from each layer's mask R, mapped to 0.60..1.0 and wired
     to `MP_AMBIENT_OCCLUSION`.
   - `make_textured_material()`: all stone/bark/metal/suit/chitin materials now consume their `_M` map
     for per-pixel roughness modulation (0.55 bias, clamped 0.05..1.0), AO (0.55..1.0 from mask R) and
     height-based base-colour modulation (0.78..1.12 from mask B).

3. **Water shoreline fade (`Art/Source/generate_assets.py` + `M_Water_Tex`)**
   - `build_water_plane()` rebuilt with 72 segments and 5 concentric rings (648 tris vs 384) and a vertex
     colour attribute: R/G = shore fade (1 at centre → 0 at outer rim), B = ripple phase.
   - `M_Water_Tex`: base-colour mixes deep teal → shallow green-teal by vertex R; opacity =
     `lerp(0.22, 0.92, vc.R) + 0.36 * Fresnel` saturated, dissolving the disc rim into the wet hollow.

## Verification evidence

- Textures: `python Art/Source/generate_textures.py` — exit 0, BC+N+M written for 9 surfaces
  (confirming `T_Regolith_M.png` 2.5 MB, `T_Rock_M.png` 8.8 MB, etc.).
- Meshes: headless Blender 5.3.1 `generate_assets.py` — exit 0, 32/32 FBX (`SM_WaterPlane` 648 tris).
- Import: `UnrealEditor-Cmd -ExecutePythonScript=Art/Source/import_assets.py` — exit 0,
  `SUMMARY: 32 meshes imported, 0 failed, 34/34 textures`.
  (Note: the first run via `-run=pythonscript` hit the known post-save `CurrentApplication.IsValid()`
  headless Slate assert; that run had already deleted `Game/Content/Art/Meshes` before asserting. The
  directory was restored from git and the working `-ExecutePythonScript` form re-imported all 32 meshes
  cleanly — verified 32 `SM_*` + 62 `M_*` assets on disk.)
- Map rebuild: `-run=pythonscript make_landing_basin.py` — exit 0, `LF_LEVEL_OK saved=True`, 0 errors
  (12 known deprecation warnings). First rebuild had `M_Terrain` ComponentMask failures; fixed and
  rebuilt (`cycle3_map2.log`).
- Cook: `-run=Cook -TargetPlatform=Windows` — exit 0, **622/622 packages, 0 error(s), 0 warning(s)**
  (`cycle3_cook2.log`). The earlier cook caught `M_Terrain` failing to compile with default-material
  fallback; it is now verified compiling clean.
- Game build: `Tools/build-tools/build.ps1 -Target Game` — Result: Succeeded, exit 0, exe 20:40:41.
- LFART: 14/14 shots written, exit 0 (`cycle3_lfart2.log`), 0 `Failed to compile` /
  `Invalid shader map` / `missing bUsedWith` / `Default Material` / Ensure / Fatal lines.
  Archive: `Documentation/VISUAL_OVERHAUL/gallery/21_pbr_masks_water_20270101_1508/` (14 PNG + log + metrics.txt).
- Headless smoke: `-nullrhi -lfautotest -lfquitafter=45` — exit 0, authority 19 passed / 0 failed,
  build 4/0, demolish 3/0.

## Measured palette comparison (PIL, same metrics as VISUAL_TARGET.md)

| Shot | prev cycle 2d (luma / sh% / br% / sat / warm) | this cycle |
|---|---|---|
| ART_01_spawn_morning | 116.5 / 5.2 / 4.8 / 0.33 / +22.8 | 117.1 / 4.7 / 5.4 / 0.31 / +21.4 |
| ART_02_basin_wide_golden | 96.1 / 26.8 / 2.7 / 0.41 / +36.5 | 94.4 / 26.6 / 3.0 / 0.38 / +30.2 |
| ART_03_crystal_close | 90.4 / 40.4 / 10.8 / 0.28 / +21.7 | 94.3 / 33.6 / 10.6 / 0.26 / +21.3 |
| ART_06_basin_sunset | 46.9 / 73.2 / 2.3 / 0.29 / +10.9 | 47.5 / 72.3 / 2.3 / 0.24 / +7.9 |
| ART_11_pond_canopy | 110.6 / 15.3 / 9.0 / 0.37 / +9.3 | 112.2 / 14.3 / 10.1 / 0.35 / 0.0 |
| ART_12_hero_crystal_spire | 108.0 / 32.0 / 18.7 / 0.45 / −46.3 | 107.9 / 31.2 / 18.7 / 0.47 / −49.0 |
| ART_14_new_species_grove | 110.2 / 16.3 / 7.7 / 0.40 / +17.2 | 111.9 / 15.4 / 8.1 / 0.36 / +7.2 |

Luma, shadow%, bright% and crystal/warmth readings stay in the verified cycle-2d band (no blowout,
no crush); wider shots show slightly lower warmth and saturation from the added mask-driven AO and
height-based base-colour breakup.

## Remaining gaps / honest limits

- No multimodal image inspection was possible in this session (image attachments were rejected by the
  model), so visual judgement is based on measured frame statistics and log evidence, not eyeballing
  pixels. The mask-driven AO/roughness/height effects are verified as compiling and rendering without
  fallback, not artistically scored by eye.
- `M_Terrain` intensity is conservative (AO floor 0.60, rock height bias 0.35, moss 0.55, damp 0.40)
  to avoid darkening the verified day palette; may be tuned after a human visual review.
- Still open from the remaining list: richer multi-species flora/creature animation, layered distant
  mountain ranges, refraction/planar reflection for water, weather/Niagara depth, HUD polish.
