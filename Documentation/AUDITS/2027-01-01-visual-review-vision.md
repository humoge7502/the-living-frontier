# Visual review (vision_analyze) — 2027-01-01

First time the vision backend worked since 2026-12-31 afternoon. Reviewed the 14:09 QA set
(before this cycle's grade pass) and the 15:35 set (after it) on LFQA_01 spawn, LFQA_02
basin wide, LFQA_03 ferrite close, LFQA_04 scenery line.

## Scores

| Shot | Before grade pass | After grade pass |
| --- | --- | --- |
| LFQA_01 spawn ground | 3/10 | 3/10 |
| LFQA_02 basin wide | 3/10 | 3/10 |
| LFQA_03 ferrite close | 2.5/10 | — |
| LFQA_04 scenery line | 3/10 | — |

## Persistent defects (reported in every shot)

1. **Ground**: "blurry, soft, stretched, blotchy, painted-on" — repeating low-frequency
   patches, no micro-detail (pebbles, grain, cracks), no visible normal relief. Splat
   transitions (grass <-> dirt) are airbrushed/muddy.
2. **Foliage**: oversaturated, uniform neon-green; "blob-like flat-shaded canopies"; reads
   as asset-store low-poly. No per-instance variation, no leaf-level detail, no translucency.
3. **Lighting / atmosphere**: flat ambient + harsh near-black cast shadows; uniform grey fog
   washing the mountains; low-poly smooth "clay" mountains with stretched textures; cyan
   crystal / portal glow blooms too hard.
4. **Props / integration**: the workbench + vendor terminals read as "office kiosks / desks";
   props and plants look "pasted on" (no contact AO/soil blending); character reads stiff.
5. **Specific artefact (LFQA_01)**: a smooth **egg-shaped grey boulder** embedded in the left
   mountain flank (likely a landmark base — `SM_HeroCrystalSpire` basalt dome — or a mis-scaled
   rock outcrop) — breaks immersion immediately.

## What the grade pass changed (measured on the shots)

- Green-dominant: LFQA_01 92.1 % -> 87.0 %, LFQA_02 74.0 % -> 67.7 %.
- Sky top band (LFQA_01): [189,200,212] -> [182,194,207] (less blown); LFQA_02 [176,173,174]
  -> [165,160,157].
- Fog/lighting values: sun 9.5 -> 11.0, light_source_angle 1.15 -> 1.8, skylight 1.05 -> 0.70,
  fog_density 0.020 -> 0.013 (runtime 0.022+0.010 -> 0.013+0.006), fog_max_opacity 0.78 -> 0.62,
  volumetric extinction 0.55 -> 0.45, AO 0.65/220 -> 0.95/260, bloom 0.24 -> 0.14,
  saturation 1.06 -> 0.92, contrast 1.05 -> 1.12, exposure bias 0.10 -> 0.0.
- Terrain material: detail tile 2.5 m -> 7.1 m (wp_scale 0.004 -> 0.0014), macro tile
  29 m -> 95 m (0.085 -> 0.075).
- Foliage tints desaturated: leaf (0.42,0.74,0.46) -> (0.44,0.62,0.40), frond -> (0.42,0.60,0.38),
  grass -> (0.45,0.62,0.38).

## Next targets (priority order)

1. Fix the egg boulder artefact on the left mountain.
2. Foliage: per-instance hue/brightness variation (`PerInstanceRandom` in the foliage
   material), deeper desaturation, darker canopy undersides.
3. Ground: add a high-frequency detail (grain/pebble) layer + stronger detail normal; break
   the vertex-splat boundary with noise.
4. Terminal/workbench restyle away from "office kiosk".
5. Mountain/cliff material: stronger stratification normals, less uniform fog.
