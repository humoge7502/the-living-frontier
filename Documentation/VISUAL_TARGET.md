# VISUAL TARGET — THE LIVING FRONTIER

Source: four reference images the owner supplied on 2026-12-31 (files below) plus their four
target categories. **Note:** the vision tool returned "no vision support" when this file was
written, so the palette / luminance numbers below were extracted with PIL from the images
themselves; a semantic description of each image (what is in it) is still owed once vision is
available. The images themselves stay outside the repo (owner's cache folder).

| Target category (owner's words) | Reference file | Extracted character (PIL) |
|---|---|---|
| **Alien vegetation** — natural, dense, detailed, biologically believable | `trip-ice-shell.png` (1280x720) | Dark, saturated deep-green canopy: mean luma 68, 56 % deep shadow, saturation 0.48, green-dominant (avg RGB 60,73,43). Palette `#14190B #1F2B12 #2A3119 #3C4928 #5C7141 #94AC80` (deep forest to pale sage highlights) |
| **Landscape** — large-scale terrain, geological detail, atmospheric depth | `wise-gold-word.png` (1440x810) | High-key, desaturated cool violet-grey haze: mean luma 133, only 2 % shadow, saturation 0.14, cool (136,131,144). Palette `#4F515C #71707F #828091 #9F8E98 #B8ABBA #DED4DD` — layered aerial perspective, pale lavender fog, soft light |
| **Rendering** — high-quality lighting, materials, reflections | `drive-gray-white.png` (1280x720) | Low-key, contrasty violet-charcoal materials with a rose specular accent: mean luma 62, 63 % shadow, saturation 0.25 (69,59,70). Palette `#1B1A25 #252737 #332C34 #3F3A45 #5D505A #B1878A` (rose rim/highlight) |
| **Crystals** — detailed geological formations, not cartoon primitives | `power-sun-mark.png` (1920x1243) | Warm sunlit amber/gold rock-and-crystal: mean luma 129, 12 % shadow, 17 % bright, saturation 0.44, strongly warm (+71 R-B). Palette `#433428 #695543 #946B47 #C7925E #E5B679 #F3DBA4` (umber to pale gold highlights) |

Overall direction: **grounded, naturalistic sci-fi** — no neon-cartoon palette. Deep green organic
density, cool pale atmospheric depth in the distance, low-key charcoal/rose materials in shade,
and warm amber-gold crystal/rock with bright cream highlights in direct sun.

## What each target means in the pipeline (current assets)

| Target | Pipeline knobs (existing) |
|---|---|
| Alien vegetation | `Art/Source/generate_textures.py` (`T_Leaf_CL`, `T_Frond_CL`, `T_Moss_BC/N`, `T_Bark_BC/N`), `Art/Source/generate_assets.py` (`SM_AlienTree`, `SM_SpireTree`, `SM_Shrub` canopies/frond whorls must read as layered, varied, dense foliage — not single blobs), `LFBlockoutGenerator.cpp` scatter densities (420 shrubs, 55 spire trees, tree/rock scatters) |
| Landscape | `Art/Source/generate_textures.py` (`T_Regolith_BC/N`, `T_Rock_BC/N`), `Tools/world-generator/make_landing_basin.py` (`M_Terrain` macro/detail blend, terrain vertex-colour rock/regolith weights), `SM_BasinTerrain` heightfield; `LFDayCycle` + sky atmosphere + volumetric fog tint/height for aerial perspective (target the cool `#71707F`–`#DED4DD` haze ramp, not flat grey) |
| Rendering | SkyAtmosphere/skylight/exposure + post-process in `make_landing_basin.py`; `T_Metal_*`, `T_Suit_*`, `T_Chitin_*` roughness/metalness; reflection/roughness on wet/crystalline surfaces; low-key fill with a warm rim (sun) vs cool ambient |
| Crystals | `T_Crystal_BC/N` + crystal emissive in `make_landing_basin.py` (`M_Crystal`-style unlit/emissive mix), `SM_FerriteCluster`/`SM_Rock` geometry in `generate_assets.py`: faceted, layered, strata/termination geometry with varying scale (target `#C7925E`–`#F3DBA4` sunlit body, `#433428` crevices; emission subtle, never saturated neon) |

## Acceptance (how this file gets updated)

For each category: a before/after pair of real `-lfvisualqa` frames on the same vantage, the
palette/luminance numbers of the after frame measured the same way as above, and a one-line
verdict against the reference stats. No category is marked met on art alone.

## Coordination

The "CRITICAL VISUAL TRANSFORMATION MISSION" (same target) is being executed by another Hermes
session in this same working tree (uncommitted art pass: new textures, meshes, `make_landing_basin.py`,
`LFBlockoutGenerator`, `LFArtDirectionSubsystem`, map rebuilds/cooks; audit
`2026-12-31-visual-perf-report.md` at 20:11). Only one session should drive the art pipeline at a
time — edits, imports, cooks and exe builds from two sessions raced each other three times on
2026-12-31.

## Measured baseline vs target (2026-12-31, packaged 19:43 shots, PIL, same method)

| Shot | luma | shadow % | bright % | sat | warm (R−B) | dominant palette |
|---|---|---|---|---|---|---|
| LFQA_01_spawn_ground | 121 | 2 | 4 | 0.29 | +15 | `#766E53 #867C64 #92A5B1 #55573F` |
| LFQA_02_basin_wide | 120 | 1 | 1 | 0.28 | +27 | `#757455 #858067 #889174 #606045` |
| LFQA_03_ferrite_close | 122 | 4 | 0 | 0.34 | +33 | `#7C7755 #87845F #929D73 #52583D` |
| LFQA_04_scenery_line | 122 | 4 | 9 | 0.27 | +24 | `#74674E #888169 #B3B5B2 #534837` |
| LFQA_05_from_range | 119 | 0 | 6 | 0.30 | +34 | `#857860 #7A6C50 #665840 #9F9A89` |

Gap to each target:
- **Alien vegetation** (target luma 68, 56 % shadow, sat 0.48, deep green `#14190B..#5C7141`):
  current frames average luma ~120 with 0–4 % shadow and khaki-dominant palettes — there is no
  deep canopy shade mass and no saturated green foliage mass in frame. Biggest gap.
- **Landscape** (target luma 133, sat 0.14, cool −8, violet-grey `#4F515C..#DED4DD`):
  current frames are warm (+15..+34) and more saturated (0.27–0.34) with a khaki palette; the
  aerial perspective is warm dust, not a cool violet-grey haze ramp.
- **Rendering** (target luma 62, 63 % shadow, rose accent `#B1878A`): current frames are high-key
  with no low-key contrast; no rose/rim specular read anywhere.
- **Crystals** (target warm gold `#C7925E..#F3DBA4`, 17 % bright): current bright share 0–9 %;
  crystal clusters do not read as faceted gold-lit formations.

Order of attack: (1) light + atmosphere (exposure, sun/skylight balance, cool fog tint → lifts
shadow%, cools landscape), (2) vegetation density/colour (deep green canopy textures + more,
larger foliage mass → drops luma and raises sat/green), (3) crystal material/emission + facet
geometry (raises bright% and warm gold), (4) re-measure every `-lfvisualqa` frame against this
table.

## Audit of the concurrent art pass — cycle 2 dev shots (2026-12-31 00:04 / map 23:52)

Measured with the same PIL method on the dev `-lfvisualqa` set captured after the other session's
next cook (map 23:52, shots 00:04):

| Shot | luma | shadow % | bright % | sat | warm | palette |
|---|---|---|---|---|---|---|
| LFQA_01_spawn_ground | 126 | 1 | 15 | 0.25 | +13 | `#5D6642 #BCC2C6 #4D533C #7E876B` |
| LFQA_02_basin_wide | 124 | 1 | 2 | 0.26 | +23 | `#848266 #6E7350 #5B5F45 #9DA494` |
| LFQA_03_ferrite_close | 123 | 0 | 2 | 0.25 | +29 | `#706C52 #8A866B #5B543F #AAA790` |
| LFQA_04_scenery_line | 121 | 6 | 11 | 0.29 | +29 | `#6E5E43 #8E816D #BDBBB5 #4B402C` |
| LFQA_05_from_range | 113 | 5 | 1 | 0.30 | +30 | `#6D6141 #A4A29C #50482E #7C785A` |

Against the 19:43 baseline (luma 119-122, shadow 0-4 %, sat 0.27-0.34, warm +15..+34) the palettes
are still khaki/olive; none of the four target rows is reached yet:

- **Vegetation**: sat 0.25-0.30 vs 0.48, shadow 0-6 % vs 56 %, no deep-green foliage mass
  (`#14190B..#5C7141` absent from the dominant colours).
- **Landscape**: still warm +13..+30 vs cool -8, sat ~0.26 vs 0.14, no violet-grey haze ramp.
- **Rendering**: still high-key (shadow 0-6 % vs 63 %), no rose specular accent.
- **Crystals**: bright share 1-15 % (spawn shot 15 % from the pale sky highlight, not gold);
  no `#C7925E..#F3DBA4` warm-gold read.

Next cycle must move the dominant-colour rows, not just detail: exposure/sun-vs-skylight contrast
and a cool fog tint first (raises shadow % and cools the landscape), then a deep-green canopy
texture + denser/larger foliage masses, then gold faceted crystal material/geometry.
