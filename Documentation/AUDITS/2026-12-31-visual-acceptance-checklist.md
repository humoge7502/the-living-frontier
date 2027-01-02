# Visual acceptance checklist — 2026-12-31

Scored against §21 "VISUAL ACCEPTANCE CRITERIA" of the mission brief. Status key:
**Done** = implemented, built, cooked, captured and verified by logs / pixel statistics;
**Partial** = implemented but the bar is only partly met;
**Pending review** = implemented, but the screenshot has not been eyeballed because the
vision backend was unavailable for the latter half of the day.

Evidence sources: `Documentation/AUDITS/2026-12-31-visual-transformation-summary.md`,
`2026-12-31-visual-perf-report.md`, `.git/harness_visual_weather_verify.md`, the QA set
`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_01..20_*.png`
and the pixel-stat probes described in the art-pipeline skill (`png_stats.py`).

## Terrain

| Criterion | Status | Evidence |
| --- | --- | --- |
| No obvious flat repetitive prototype ground | Done | `M_Terrain` 3-layer vertex-colour blend (regolith / rock / moss) with 0.115x macro sampling; 14 m moss mottle after a 76 % green "lawn" was measured and fixed (foreground green 77-80 % → ~0-10 %) |
| Natural terrain variation | Done | `SM_BasinTerrain` 201x201 heightfield with noise crater rim (18-55 m) closing the horizon; pond bank berm; sky-facing normals; plus the other lane's distant mountains |
| High-quality surface materials | Done | Procedural PBR sets: `T_Regolith_BC/N`, `T_Rock_BC/N`, `T_Moss_BC/N`, `T_DampSoil_BC/N` — baked albedo+normal at 768 px, macro/detail blended |
| Convincing geological detail | Partial | Noise-displaced rocks (`SM_Rock`, `SM_RockOutcrop`), faceted crystal clusters on host rock, rim ridges, monoliths; still low-poly by AAA standards |

## Vegetation

| Criterion | Status | Evidence |
| --- | --- | --- |
| No primitive cartoon placeholder trees in the playable area | Done | `SM_AlienTree` rebuilt (fluted S-trunk, buttress roots, forked limbs, 49 masked leaf cards), `SM_SpireTree` (frond whorls), `SM_Shrub` rosette; 90 + 55 + 420 instances via seeded scatter |
| Multiple believable plant species | Done | Umbrella tree, spire tree, shrub fern, plus grass tufts and bio-flora from the other lane |
| Natural distribution | Done | Deterministic seeded placement (stream order kept so earlier layouts are unchanged); 7-190 m radius, scale/rotation jitter, no collision on ground cover |
| Appropriate animation and shading | Partial | Masked two-sided foliage materials with wind sway (`wind_amp`), shadow casting; per-instance wind phase not yet unique per plant |

## Crystals

| Criterion | Status | Evidence |
| --- | --- | --- |
| Production-quality geometry | Partial | `SM_FerriteCluster`: 7 hexagonal prisms with faceted terminations on a displaced host rock (468 tris) |
| Realistic material response | Done | `M_Crystal_Tex`: `T_Crystal_BC/N`, violet tint (0.52/0.30/0.98), emissive 0.12, roughness map from texture — restrained glow, not neon |
| Natural placement | Done | Seeded clusters around the basin; ferrite resource nodes use the same mesh |
| Distinctive mineral identities | Partial | Violet emissive crystal vs. glossy obsidian monolith vs. stone/regolith; only one crystal mineral type |

## Environment

| Criterion | Status | Evidence |
| --- | --- | --- |
| Believable mountains and distant scenery | Done | Noise crater rim + `SM_DistantMountains` (other lane) filling the horizon; fog layers |
| Atmospheric perspective | Done | Exponential height fog (density 0.028-0.040, volumetric reach 180 m, cutoff 550 m) + distance haze; dust fronts add surges |
| Rich world composition | Done | Crystals, ruins, pond, shrubs, grass, trees, rocks, dust motes, star dome, clouds, rain; 20 QA camera shots cover the basin |
| Environmental storytelling | Done | 4 lore-site ruin compositions (pillar ring at Choir_Ruins, monolith at Quiet_Monolith, Obsidian_Arch, Ruin_Spire) + 12 discovery sites |

## Lighting

| Criterion | Status | Evidence |
| --- | --- | --- |
| Natural daylight | Done | SkyAtmosphere + movable sun (9.0), skylight (real-time capture), sky band RGB verified (~blue daylight gradients) |
| Convincing shadows | Done | Directional shadows + VSM per quality level; ping-pong shadows in screenshots |
| Appropriate global illumination | Done | Lumen diffuse GI enabled (DefaultEngine.ini `r.Lumen.DiffuseIndirect.Allow:1`); per-preset Lumen quality in the scalability file |
| Beautiful sunsets | Done | `LFDayCycle` warm tint sweep, orange sky band measured ~[161,120,60] at TimeOfDay 0.5 |
| Distinctive nighttime presentation | Done | Night moon (0.40, cool blue, -52° pitch), `SetAtmosphereSunLight` off, sky darkens, `SM_StarDome` with 2048x1024 star map, stars hidden until Day ≤ 0.05 |

## Materials

| Criterion | Status | Evidence |
| --- | --- | --- |
| Consistent physical appearance | Done | All world meshes re-pointed at built PBR materials after every re-import (`apply_mesh_material_overrides`); textures share a common palette generator |
| No obvious primitive plastic look | Done | Roughness/specular maps per surface; chitin/metal/suit sets replace flat default materials; emissive kept low |
| High-quality textures | Partial | 512-768 px procedural, tileable; adequate at gameplay distances, not 4K film-grade |
| Appropriate surface variation | Done | Two-scale sampling in `M_Terrain`, vertex tints, moss mask, normal maps |

## Character

| Criterion | Status | Evidence |
| --- | --- | --- |
| Improved presentation | Done | `SM_Explorer` UVs + `M_Suit_Tex` / `M_Suit_Dark_Tex` ceramic armour/under-suit; visor emissive kept |
| Believable animations | Partial | Other lane added procedural creature bob/sway/lean/bank and idle breath in `LFCreature.cpp`; explorer still uses the base locomotion + authored poses (no skeletal animation) |
| Proper integration into the environment | Done | Character shadows/lighting from the same rig; scale 1.8 m against props/terrain |

## Interface

| Criterion | Status | Evidence |
| --- | --- | --- |
| Premium visual language | Done (prior pass) | Teal-glass HUD with cyan hairlines, styled UMG widgets; untouched this session |
| Clear hierarchy | Done (prior pass) | Panel layouts from the earlier HUD pass; 30/30 harness gates include all panel probes |
| Readable gameplay information | Done (prior pass) | All HUD probes pass in the 2-client harness |

## Performance

| Criterion | Status | Evidence |
| --- | --- | --- |
| Measured performance | Done | `LF_PERF rendered capture` instrumentation; report `2026-12-31-visual-perf-report.md` |
| No severe rendering bottlenecks | Done | Epic: 6.95 ms avg / 144 FPS at 720p, 582 draw calls, 514k prims, 284 MB textures, 1.56 GB RAM; all presets 137-167 FPS |
| Functional scalability settings | Done | `-lfscal=0..3` sweep measured; Low halves textures (126 MB) and prims (~181k). The custom `DefaultScalability.ini` currently contains non-ECVF cvars that the engine ignores (documented for the other lane) |

## Overall

| Criterion | Status | Evidence |
| --- | --- | --- |
| Substantially different from the prototype screenshot | Done | Terrain, sky, lighting, vegetation, ruins, water, weather all replaced; numeric before/after on sky bands and foliage coverage |
| Consistently strong, not one staged spot | Pending review | All 20 QA shots captured from real gameplay cameras; pixel probes look sane across them, but no human/vision review yet |
| Game remains playable | Done | 2-client harness 30/30 gates PASS, authority 18/0, discovery self-check 7/0, 0 pawn recoveries (`.git/harness_visual_weather_verify.md`) |

## What remains open

1. **Visual review pass (§16-17 "capture, inspect, fix, repeat")** — blocked: the
   `vision_analyze` backend has refused every image since the afternoon; the QA set has not
   been visually inspected by anyone since.
2. **Character animation depth** — procedural creature motion only; explorer has no skeletal
   animation.
3. **Deep water** — shallow reflective pond only.
4. **Scalability preset file cleanup** — move non-ECVF cvars out of `DefaultScalability.ini`
   (other lane's file).
