# The Living Frontier — visual transformation pass summary (2026-12-31)

Art-direction target: the "CRITICAL VISUAL TRANSFORMATION MISSION" brief (realistic alien
frontier, AAA-adjacent environment quality), executed in asset-pipeline cycles. Every cycle
ended with: regenerate → UE import → map/material rebuild → cook → 20-shot `-lfvisualqa`
capture. All content is original and procedural (no third-party assets, no licences).

## Pipeline (all reproducible from source)

- `Art/Source/generate_textures.py` — stdlib-only PBR texture synthesis (21 textures imported):
  T_Regolith BC/N, T_Rock BC/N, T_Moss BC/N, T_Bark BC/N, T_Crystal BC/N, T_Water_N,
  T_Leaf_CL (RGBA), T_Frond_CL (RGBA), T_Stars, T_Dust (RGBA), T_Suit BC/N, T_Metal BC/N,
  T_Chitin BC/N, plus a `_preview.png` contact sheet.
- `Art/Source/generate_assets.py` — Blender 5.3.1 headless mesh authoring (16 meshes):
  SM_Explorer, SM_Grazer, SM_Predator, SM_FerriteCluster, SM_Rock, SM_AlienTree,
  SM_SpireTree, SM_Shrub, SM_Workbench, SM_VendorTerminal, SM_BasinTerrain, SM_StarDome,
  SM_RuinPillar, SM_Monolith, SM_DustMote, SM_WaterPlane.
- `Art/Source/import_assets.py` — UE headless import (complex collision for terrain,
  BOX for solid props, empty for sky/particle meshes; 21 textures).
- `Tools/world-generator/make_landing_basin.py` — builds all `/Game/Materials/M_*` and the
  LandingBasin map (sky, sun, skylight, clouds, fog, post-process, terrain, star dome, pond,
  blockout generator, day cycle, wind dust); backs up the map and restores on failure.
- `Game/Source/LFWorld` — LFBlockoutGenerator (seeded scenery), LFDayCycle (day/night +
  weather), LFWindDust (dust motes).
- `Game/Source/LFGameplay/Private/LFVisualCapture.cpp` — 20-shot QA capture + `LF_PERF`
  performance instrumentation + `-lfscal=0..3` preset override.

## What changed, per system

### Terrain
- `SM_BasinTerrain` 960 m heightfield, 201x201, crater rim to close the horizon; flat Z=0
  playable floor (r ≤ 205 m) preserved; the only exception is a 0.45 m soil-bank ring
  around the pond (interior stays at Z=0).
- `M_Terrain`: three-layer blend driven by vertex colour — regolith (base) → rock (vertex R
  weight, high ground/rim) → moss/organic patches (vertex A weight, low-ground noise),
  each layer detail+macro blended (0.115x UV, 45 % macro) to break the 8 m tile; normals
  blended per layer; vertex RGB tint.
- Collision: complex-as-simple, CPU access (cooked builds), hidden 40 m spawn pad handles
  async collision streaming at session start.

### Vegetation
- `SM_AlienTree` rebuilt: S-curved fluted trunk, 6 buttress roots, 6 forked limbs +
  crown, 49 near-horizontal leaf cards per tree (masked two-sided `M_Leaf_Tex` from
  T_Leaf_CL); bark `M_Bark_Tex`.
- `SM_SpireTree`: second species — 6.3 m trunk, 6 drooping frond whorls + crown tuft
  (masked two-sided `M_Frond_Tex` from T_Frond_CL); 55 instances.
- `SM_Shrub`: 14-frond fern rosette on a woody crown, 420 instances (no collision).
- Placement: 90 umbrella trees, 55 spire trees, 420 shrubs, 70 rocks over the basin; all
  spawned after the original seeded draws so pre-existing layout stayed identical.

### Crystals and rocks
- `SM_FerriteCluster`: 7 hexagonal prism shards with faceted terminations bursting from a
  noise-displaced host rock; `M_Crystal_Tex` (T_Crystal BC/N, violet tint 0.52/0.30/0.98,
  emissive gain 0.12 — restrained, not neon).
- `SM_Rock`: 4 noise-displaced lobes, UVs, `M_Stone_Tex` (T_Rock BC/N).

### Sky, lighting, atmosphere
- `M_Terrain`/… plus map environment: SkyAtmosphere, sun (movable, atmosphere sun, 9.0
  intensity, warm 255/244/230), SkyLight (real-time capture), ExponentialHeightFog
  (0.028 density, volumetric 180 m reach, 550 m fog cutoff so the star dome stays crisp),
  VolumetricCloud (engine simple cloud material), PostProcessVolume (exposure bias, bloom,
  AO, vignette, mild saturation/contrast).
- `LFDayCycle`: full day–night cycle — sun pitch −78°·sin, sunset warmth, night "moon"
  (0.40, cool blue, fixed −52° pitch, atmosphere-sun flag dropped), SkyLight 0.25→1.05,
  dust fronts 3×/cycle (+0.020 fog, −35 % sun), fog density drift.
- Night stars: `T_Stars` → `M_Stars_Tex` (unlit, two-sided, is_sky, +dark-blue floor) on
  `SM_StarDome` (700 m), tagged `LF_Stars`, hidden while `Day > 0.05`.
- Wind dust: `ALFWindDust` — 150 instanced translucent motes (T_Dust, `M_Dust_Tex`) drifting
  with gusts in a camera-following box.

### Water
- `SM_WaterPlane` (20 m radius disc) with `M_Water_Tex` (translucent, roughness 0.06,
  specular 0.65, T_Water_N ripple normal, Fresnel→opacity), placed at (4500, 7800, 2) as
  `LF_Pond`; soil-bank berm ring in the terrain hides the disc edge; no collision.

### Ruins / environmental storytelling
- `SM_RuinPillar` (stepped plinth, three drum sections, broken top) and `SM_Monolith`
  (4.6 m tapered obsidian slab, `M_Obsidian_Tex`), spawned at four lore sites:
  Site_Ruin_Spire (3 pillars), Site_Choir_Ruins (ring of 9), Site_Quiet_Monolith (1),
  Site_Obsidian_Arch (2).

### Character, creatures, outpost props
- UVs (`uv_box`) added to SM_Explorer, SM_Grazer, SM_Predator, SM_Workbench,
  SM_VendorTerminal; slots re-pointed to `M_Suit_Tex`, `M_Suit_Dark_Tex`, `M_Metal_Tex`,
  `M_Chitin_Tex`. Visor, terminal screens, trim lights and creature eyes remain authored
  emissives.

### Performance

Measured on the cooked Development Game build, 1280x720, 20-shot capture (details in
`2026-12-31-visual-perf-report.md`):

- Epic (3): avg 6.95 ms / 144 FPS, p95 8.42 ms, 582 draw calls, 514k primitives,
  284 MB texture memory, 1.56 GB process memory.
- Preset sweep Low→Epic holds 137–167 FPS; Low cuts textures to 126 MB and primitives
  to ~181k.

## Verification notes

- QA: 20 screenshots per run in `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_*.png`.
- The `vision_analyze` backend went offline partway through the day and stayed down, so the
  later cycles were verified by logs plus stdlib PNG pixel statistics (sky-band RGB for
  time-of-day, green-dominant fraction for foliage/moss coverage, bright-blob counts for
  stars, projected-region sampling for the pond).
- **A human/vision review of the current LFQA set is still pending** — that is the main
  open item.

## Known gaps

- No rain/storm weather beyond dust fronts and gusts.
- Water is a shallow flat disc (no depth/refraction/caustics).
- Creatures/explorer still use simple authored poses (no skeletal animation).
- Distant mountains rely on the existing crater rim; a separate distant-mountain mesh was
  not added here (another workstream began adding one — its pending entries briefly
  showed up in the shared import list).
- HUD was already a styled teal-glass/cyan-hairline UMG pass; not touched here.
