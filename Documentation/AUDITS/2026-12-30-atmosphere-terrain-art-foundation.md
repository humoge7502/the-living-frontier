# Atmosphere, terrain and ground-material foundation (T-195) — 2026-12-30

First art pass on the Landing Basin's environment layer: the packagable build now has a real
sky, a physical sun + captured sky light, volumetric fog, a graded post-process, an authored
crater-basin terrain heightfield with complex collision, an original tiling regolith texture
pair and a world-planar UV terrain material. Previously the map rendered under a black void
sky on a flat 400 m cube with flat-colour materials (visual QA shots: `LFQA_01..05`).

All work is original and reproducible from source: Blender script + stdlib PNG generator +
editor Python scripts in `Art/Source/` and `Tools/world-generator/`.

## What changed

### Environment (Tools/world-generator/make_landing_basin.py)
- `SkyAtmosphere` actor (dusty ground albedo `Color(128,116,96)`) — replaces the black void.
- `DirectionalLight` (`LF_Sun`): movable, intensity 11.0 (8.0 in the first pass; raised for
  shadow contrast), `atmosphere_sun_light=True`,
  `light_source_angle=1.1` (soft penumbra), shadow distance 600 m, volumetric scattering 1.6.
- `SkyLight` (`LF_SkyLight`): movable, **`real_time_capture=True`**, intensity 0.80 (1.0 in
  the first pass) — shadowed sides now receive sky ambient instead of crushing to black.
- `ExponentialHeightFog` (`LF_Fog`): volumetric fog on, density 0.024 (0.018 first pass),
  falloff 0.22, max opacity 0.90, start distance 600 cm, directional scattering exponent 6.
- `PostProcessVolume` (`LF_PostProcess`, unbound): exposure bias +0.35, bloom 0.45,
  AO intensity 0.65 / radius 220, vignette 0.28, saturation 1.06, contrast 1.04.
- Terrain actor `LF_Terrain` placed at the origin (required assets are now `SM_BasinTerrain`,
  `T_Regolith_BC`, `T_Regolith_N`, `M_Terrain`; the script warns and skips if absent).

### Terrain (Art/Source/generate_assets.py → `SM_BasinTerrain`)
- 960 m × 960 m heightfield, 201 × 201 vertices (4.8 m grid, **80,000 tris**, 1.78 MB FBX).
- Exactly **Z=0 inside r ≤ 205 m** so every gameplay position stays valid: 26 ferrite nodes,
  9 discovery sites (max radius 175 m), 4 grazers + 1 predator, rocks/trees (≤185 m),
  workbench + two kiosks (≈4.5 m). Measured from `LFBlockoutGenerator.cpp` constants.
- Beyond 205 m: smoothstep ramp into a crater rim (ridge 14–55 m high: 3/5/8-lobe angular
  profile + 95 m and 34 m value-noise), with a lower saddle toward the spawn look bearing
  (35°) so the skyline reads from the first view; outer ground rises toward the mesh edge
  (10–30 m more) so the horizon is closed by terrain, never the lower sky dome.
- Corner vertex colours tint the floor warm dust `(1.00, 0.95, 0.84)` and the rim cooler
  rock `(0.83, 0.84, 0.90)` (height-driven, 2–24 m ramp).
- Author UVs are world-planar in **8 m tile units** (`x/8, y/8`).
- `Art/Source/import_assets.py`: `SM_BasinTerrain` is imported without auto collision, then
  `BodySetup.collision_trace_flag = CTF_UseComplexAsSimple` and `allow_cpu_access = True`
  (verified on the asset: `CTF_USE_COMPLEX_AS_SIMPLE`, `allow_cpu_access True`,
  `simple=0`). All other meshes keep the simple box collider (KI-024).

### Textures (Art/Source/generate_textures.py → /Game/Art/Textures)
- `T_Regolith_BC.png` 768² sRGB base colour; `T_Regolith_N.png` 768² tangent-space normal
  (512² in the first pass; raised for close-up sharpness).
- Pure-stdlib generator: periodic, domain-warped value-noise fBm (octaves 8..256) so tiles
  wrap seamlessly and no lattice/checkerboard pattern is visible; muted olive-umber palette
  (dark 62,58,44 · mid 104,99,72 · light 148,139,106 · lichen accent 134,140,112), crevice
  darkening and ±26 grain. Normal map from the same height field (DirectX green, strength 13).
- Imported with `TC_NORMALMAP` / sRGB off (N) and `TC_DEFAULT` / sRGB (BC), texture group
  World / WorldNormalMap.

### Material (make_landing_basin.py → `/Game/Materials/M_Terrain`)
- `TextureSample(T_Regolith_BC, UV0) × VertexColor → BaseColor`,
  `TextureSample(T_Regolith_N, UV0) → Normal`, Roughness 0.92, Specular 0.30.
  Graph verified by walking inputs (Multiply ← TextureSample + VertexColor; UVs from mesh).
- The previous world-position UV attempt (ComponentMask → Multiply → UVs) rendered as one
  constant texel (flat taupe) and was replaced by mesh UVs; the material node chain was
  proved correct via `MaterialEditingLibrary.get_inputs_for_material_expression` while
  diagnosing, so the cause is recorded as a WorldPosition/ComponentMask pin (not re-tested).

### World builder (Game/Source/LFWorld/Private/LFBlockoutGenerator.cpp)
- Removed the flat 400 m ground cube spawn (now the terrain hero) and the unused
  `GroundMesh`/`GroundMat` constants.
- **Spawn pad**: hidden 40 m × 40 m × 2 m cube, top at Z=0, `QueryAndPhysics`, all channels
  Block, `ECC_Visibility` ignored. Reason: the 12.8 MB terrain mesh's collision bulk data
  streams in asynchronously in a cooked build; a headless dev-exe run (`.git/art_ground_test1.log`)
  showed the spawn pawn free-fall from Z=250 to Z=−2388 during the first 2 s (one recovery)
  before the collider became resident. With the pad, the same run logs 0 recoveries
  (`.git/art_ground_test2.log`).
- Workbench and both vendor kiosks now spawn at **Z=0** instead of Z=55: with the authored
  base-origin meshes and cube kiosks the old constant left them hovering 55 cm above the
  terrain (visible in earlier visual-QA frames).

### Second pass (same day): props + sharpness
- `SM_AlienTree` rebuilt: 10-segment leaning trunk, 6 root flares, 3 forked branches and 5
  canopy lobes (604 tris, was 348 — three blobs on a stick).
- `SM_Rock` rebuilt: 4 overlapping noise-displaced lobes (1280 tris, was 320) for a broken,
  multi-lobe silhouette instead of one squashed sphere.
- Textures 512²→768², added a 256-cell octave, normal strength 10→13; sun 8→11, skylight
  1.0→0.8, fog density 0.018→0.024 for stronger directional contrast. Re-imported, map
  rebuilt, re-cooked (494 packages, `.git/cook_art2.log`), visual QA `.git/lfqa_env6.log`.

## Verification (all on 2026-12-30, after the final build)
- **Build**: `Tools/build-tools/build.ps1 -Target Both` → Editor Succeeded (70.12 s), Game
  Succeeded (38.19 s retry after a concurrent link lock), exe `13:59:24`.
- **Cook**: `UnrealEditor-Cmd <uproject> -run=Cook -TargetPlatform=Windows` → exit 0,
  494 packages, `LandingBasin.umap` 9,281 B / `SM_BasinTerrain.uexp` 12.8 MB /
  `T_Regolith_*.uasset` present in `Game/Saved/Cooked/Windows/LivingFrontier/Content`
  (previously the cooked tree was stale and the dev exe had no terrain at all — the root
  cause of the T-186/T-189 17/27 harness runs).
- **Headless dev-exe self-check** (`.git/art_ground_test2.log`, exe 13:59:24, cooked content,
  `-lfautotest -nullrhi -lfquitafter=60`): 0 `recovered pawn` lines, authority self-check
  **19 passed / 0 failed**, build check C passed, demolish self-check **3 passed / 0 failed**.
- **Multiplayer harness** (`Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100`):
  report `.git/harness_art1.md` **27/27 gates PASS** (`Verdict: all checks passed`), authority
  19/0, replication tick 109/110, RPC probe PASS, all panel/trade/chat gates PASS; re-run after
  the second art pass (new tree/rock meshes, 768² textures, map lighting) in
  `.git/harness_art2.md`: **27/27 PASS**, authority 19/0; headless re-run
  `.git/art_ground_test3.log`: 0 recoveries, authority 19/0, demolish 3/0.
- **Visual QA**:
  - Editor `-game -lfvisualqa` runs `.git/lfqa_env1..4.log` (1280×720, real D3D12, uncooked) —
    shots in `Game/Saved/Screenshots/WindowsEditor/`.
  - Cooked dev exe `-lfvisualqa` (`.git/lfqa_env5.log`, 1280×720, real D3D12) — shots in
    `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_01..05_*.png`
    (1.7–2.0 MB each). All five frames inspected (vision analysis): sky gradient + horizon
    hills present, mottled regolith ground readable, kiosks/bench seated on the ground,
    earlier checkerboard texture and floating-cuboid defects gone.
- **Assets re-imported** (`-ExecutePythonScript=Art/Source/import_assets.py`): 8 meshes
  imported, 0 failed, 2/2 textures; collision rebuilt as BOX for the 7 non-terrain meshes.

## Honest limits (what this is and is not)
- This is **stylized early-prototype art, not production/AAA**: visual rating moved from
  "blockout/test scene" (≈3/10) to "early prototype with a coherent environment" (≈5–6/10 on
  the spawn frame; the wide vista still reads sparse/rough). KI-011 stays open.
- Props are still primitive: lollipop trees, blob rocks, plain box kiosks; no clouds; one
  static time-of-day sweep (LFDayCycle unchanged, dark-ish sun intensity kept in legacy
  scale); no Lumen/atmosphere tuning beyond the values above; no post-process weather.
- Terrain UVs are world-planar: texture stretches on steep rim slopes and the 8 m tile
  repeats visibly in the mid-ground. No detail/macro variation layer yet.
- Complex collision on an 80k-triangle mesh is used as simple collision — correctness
  verified (harness 27/27, headless 19/0) but frame-time impact was not measured (headless
  harness numbers are -nullrhi; no real-renderer perf capture of the new terrain).
- Terrain/map changes only reach the dev exe after `-run=Cook`; the packaged `Dist/Windows`
  candidate was **not** rebuilt after this pass (package refresh pending).
- Visual QA PNGs were inspected by automated vision analysis, not by a human at the monitor.
- The regenerated 7 existing FBX/uasset files are the same meshes re-exported/re-imported by
  the updated pipeline; `Art/Source/fbx/*.fbx` and `Game/Content/Art/Meshes/*.uasset` show as
  modified in git.
- Concurrent-agent caveat: another session was committing in the same tree throughout
  (T-186..T-194); only this agent's files were staged in this commit.
