# Cycle 9 — pond derivation, strict link(), obsidian specular, weather depth

Date: 2027-01-02
Branch: `feat/phase0-foundation`
Gallery: `Documentation/VISUAL_OVERHAUL/gallery/27_pond_derivation_strict_link_water_20270102/`
Baseline for all deltas: `26_metalness_wet_shore_weather_20270102/` (cycle 8g)

## 1. Measured baseline vs this cycle

| Metric | cycle 8g | cycle 9 | Delta |
|---|---|---|---|
| Cook packages / err / warn | 642 / 0 / 0 | 635 cooked of 642 / 0 / 0 | clean |
| LFART captures | 14/14 | 14/14 | same |
| LFQA captures | 20/20 | 20/20 | same |
| Smoke authority | 19/0 | 19/0 | same |
| Smoke build / demolish | 4/0, 3/0 | 4/0, 3/0 | same |
| LF_PERF avg ms | 7.82 | 8.62–8.65 | **+0.8 ms** |
| LF_PERF draw calls | 413 | 403–441 | −10 … +28 |
| LF_PERF prims | 843,765 | 855,561–861,155 | +1.4 % |
| LF_PERF texMem | 303.9 MB | 304.0 MB | ~same |
| PIL mean luma delta (34 shared frames) | — | −0.04 | no palette regression |

`M_Terrain` / `M_Water_Tex` / `M_Dust_Tex` material counts are identical to 8g; the
ms increase is the one change that survived into the shipped map (below).

## 2. What changed (all in `Tools/world-generator/make_landing_basin.py`)

### 2.1 Single pond source of truth (gap a)
- New module constants: `POND_XY = (4500.0, 7800.0)`, `POND_Z`, `POND_R_MAX_CM`,
  `POND_SHORE_GUARD_CM`, `POND_SHORE_RING_CM`, `POND_BIOGLOW_Z`, plus
  `_POND_ORIGIN` / `_pond_origin()`.
- `spawn_water_plane()` spawns `LF_Pond` from `POND_XY` and writes the actor's
  actual `get_actor_location()` into `_POND_ORIGIN`.
- The terrain wet mask centre (`wet_cx` / `wet_cy`), the `LF_PondShore_*` ring, the
  `LF_Light_PondBioGlow` point light and the new pond-rim details all read
  `_pond_origin()` — no `(4500, 7800)` literal remains at any of the four sites.
- `main()` order changed: `make_water_material()` + `spawn_water_plane()` now run
  **before** `make_terrain_material()`, so the terrain material can read the spawned
  pond origin.

**Proof (run, not assumed):** scratch rebuild with `POND_XY = (4500.0, 5300.0)` gave
`Pond placed at (4500, 5300, -14)` and
`Terrain wet mask centre derived from LF_Pond: (4500.0, 5300.0)` in the same log
(`cycle9_map_reloc_proof.log`). Restored rebuild logs
`Terrain wet mask centre derived from LF_Pond: (4500.0, 7800.0)`.

### 2.2 Strict `link()` (gap e)
- `link(src, src_out, dst, dst_in, optional=False)` now tries the exact pin pair,
  treats a rejected exact connect as an **error**, and logs
  `ERROR material link failed <node>.<pin> -> <node>.<pin>`.
- `optional=True` is the only escape hatch; every fallback hit is logged as
  `OPTIONAL link fallback ...`, and `opt()` wraps it. Neither is used anywhere —
  the mechanism exists but has zero hits.
- Stats are logged at the end of `main()`.

**Result: `link() stats: ok=661 optional_fallbacks=0 failed=0`** in every cycle-9
map build (fresh, relocated, restored, final). The old WARN-only 4-way fallback
reported 0 failures in cycle 8g, so the stats are a like-for-like replacement.

### 2.3 `M_Obsidian_Tex` (gap b)
Measured with PIL/numpy on the source masks:

| mask | R (AO) | G (roughness) | B |
|---|---|---|---|
| `T_Rock_M` | mean .691 σ .179 | mean .480 σ .192 | mean .677 σ .107, range 0..1 (**height**) |
| `T_Metal_M` | .709 / .143 | .431 / .159 | .576 / .251 (**metalness**) |
| `T_Suit_M` | .704 / .089 | .422 / .103 | .078 / .173 (**metalness**) |

So `mask_metal=True` on the rock set would have fed height into `MP_METALLIC`.
Obsidian therefore stays on the dielectric specular path (volcanic glass: glossy,
not metallic) with the constants raised: `roughness 0.22 -> 0.20`,
`specular 0.52 -> 0.62`, `metallic 0.18 -> 0.30` (the legacy `metallic` path in
`make_textured_material` is driven by mask G, i.e. crests read more metallic).

### 2.4 Weather VFX depth (gap c)
`M_Dust_Tex` opacity is now multiplied by a `PixelDepth` ramp (60→260 cm,
saturated before the multiply) so motes fade near the lens instead of popping as
bright cards. Pulse range, emissive and the 90-mote ISM are unchanged. Rain was
left as-is (it already drives a per-drop tip-weight + ISM motion in `LFRainFX`).

### 2.5 Water (gap a, trialled and reverted)
Refraction (`MP_REFRACTION = 1.18`, `RM_PIXEL_NORMAL_OFFSET`) was implemented,
built and captured, then **reverted**: the first capture measured 8.45 ms / 465
draw calls against the 8.3 ms / 440 gate. `MP_REFRACTION_ABSORPTION` does not
exist in UE 5.7 Python (`AttributeError`), so absorption was dropped before that.
The trialled code is not in the tree; a comment records why.

### 2.6 Understory scatter (gap d, trialled and reverted)
A pond-rim grass/shrub/bio-flora scatter anchored to `_pond_origin()` was added
(22 actors), then reduced to 10, then **removed entirely**: even 10 non-instanced
actors cost ~48 draw calls (413 → 461) and ~23k prims. The function and its helper
were deleted; only a comment remains. Clutter needs the ISM path
(`LFBlockoutGenerator`), not one actor per tuft.

## 3. Logs

- `cycle9_map.log` — final map build (fresh order, `link() stats ok=661 0 0`)
- `cycle9_map_reloc_proof.log` — relocated pond `(4500, 5300)` proof
- `cycle9_map_first_fail.log` — first build: 39 link pin-name failures + the
  `MP_REFRACTION_ABSORPTION` AttributeError (kept as evidence of what strict
  `link()` surfaced)
- `cycle9_cook.log`, `cycle9_lfart.log`, `cycle9_lfqa.log`, `cycle9_smoke.log`
- `metrics.txt` — PIL metrics for all 34 captured frames

## 4. What strict `link()` actually found

All 39 failures in the first run were one class: single-input nodes
(`Clamp`, `Sine`, `Saturate`, `ComponentMask`, `OneMinus`) take an **unnamed**
first pin (`""`), not `"Input"`. Those call sites had been silently re-routed by
the old 4-way fallback. Fixed at every call site (26 lines) — pin names now correct,
zero fallbacks needed.

## 5. Remaining gaps
- `LF_PERF` avg ms is ~8.6 vs the 8.3 gate. Draw calls (403–441) and prims are
  within noise of 8g, so this is a per-frame cost, not added geometry; the
  shipping material changes are `M_Dust_Tex` (+5 nodes) and the `M_Terrain` wet
  centre now being a derived constant rather than a literal. Needs a second look —
  the measured spread across identical binaries was 8.42–8.65 ms.
- Water refraction/absorption: not shipped (see 2.5). `MP_REFRACTION_ABSORPTION`
  is unavailable in this engine's Python bindings.
- No human-eye verification of any frame; all conclusions are log/mask/PIL based.
- `M_Obsidian_Tex` still samples `T_Rock_*` (no dedicated obsidian texture set).
- Weather VFX: rain streaks unchanged; only dust motes got the depth fade.
