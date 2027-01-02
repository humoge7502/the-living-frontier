# Visual-Quality Audit — The Living Frontier

**Date:** 2026-12-31
**Audit lane:** Crux-alpha (Executive Art Direction / Rendering / Art-Tooling lane)
**Build under review:** cooked `-lfvisualqa` run captured **2026-12-31 15:40–15:41** (20 × `LFQA_*.png`, 1280×720) plus source/config/pipeline inspection.
**Status:** Audit complete. Transformation in progress. Nothing here claims a visual fix is verified before a real rendered frame exists.

---

## 1. Method and evidence (no assumptions about pixels)

- Inspected the real project at `C:\Users\shubh\game` (UE **5.7.4**, `Game/LivingFrontier.uproject`), not a separate demo scene.
- Viewed the actual latest rendered frames from the playable map:
  `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_01..20_*.png`.
- Preserved that exact baseline set (it is overwritten on every QA run) with a git-status manifest at:
  **`Documentation/VISUAL_OVERHAUL/gallery/00_baseline_20261231_1540/`** (20 PNG + `MANIFEST.txt`).
- Read the systems that generate the picture: world generator, day cycle, capture harness, art import pipeline, configs and build/QA scripts.
- Cross-checked renderer facts from the run log (`D3D12`, `TSR` Epic quality, `r.VolumetricFog=1`).

The four supplied target references are **quality/atmosphere references only** (dense alien jungle stream; misty mountain scale; dark ruined badlands at dusk; orange-hazed crystal concept). They are **not** assets and are not copied.

---

## 2. What the current game actually looks like (evidence)

The 15:40 frames still match the prototype description, with one recent improvement:

| Area | Observed in the real frames |
|---|---|
| Sky | **Improving** — the 15:40 run shows a blue sky with soft clouds (a parallel pass added sky/cloud actors around 15:39). Earlier 15:23 frames were a flat grey haze. |
| Terrain | One smooth brown heightfield with a single repeating wavy/regolith material. Close-up `LFQA_03` shows a **hard diagonal UV/chunk seam** and obvious tiling. The surrounding "mountains" are a smooth, texture-tiled **bowl rim** with a central seam (`LFQA_05`). No erosion, strata, cliffs, riverbeds, relief or material layering. |
| Trees | One low-poly mesh (`SM_AlienTree`) × **90** copies, near-uniform scale/rotation, identical flat green blob/acacia canopies. |
| Ground cover | **None** — no grass, ferns, shrubs, moss, pebbles or leaf litter. Large empty brown areas between props. |
| Rocks | One `SM_Rock` mesh × **70** copies, uniform random annulus scatter. |
| Crystals | One `SM_FerriteCluster` × **26** — toy-like purple/cyan emissive crystal clusters sitting on small rock "pucks"; uniform neon read. |
| Composition | Uniform-random scatter (`RandomGroundPoint` annuli) — no ecology, moisture/elevation logic, clusters, clearings, tree lines or region identity. |
| Scale / distance | The bowl rim is the only horizon; no distant mountain ranges, landmarks, water, or ruins meshes (discovery sites are gameplay actors/beacons, not architecture). |
| Lighting | Map `DirectionalLight` + `ExponentialHeightFog`; `ALFDayCycle` now drives a full sun/moon cycle (updated 16:06). Haze density is high and uniform, flattening depth; shadows are hard/dark; little visible GI bounce or contact AO; no color grading. |
| Post | **No `PostProcessVolume` exists** in C++ and none was evident in the frames — exposure/grade/bloom/vignette/grain are engine defaults. |
| Water | A `T_Water_N` normal texture exists, but **no water body/lake/river** is placed; the basin is dry. |
| Character/props | White blockout explorer with sphere head; primitive kiosks/workbench; simple creatures. |
| HUD | All-C++ UMG, recently re-laid-out (T-246/247/248) into a left column + top event pill + bottom hints. Information is complete but the visual language is still flat dev-panel: plain dark rectangles, default font, basic colored bars. |

---

## 3. Root-cause map (system → file/asset → why it looks primitive)

| # | Root cause | Actual location | Consequence |
|---|---|---|---|
| R1 | **Single tiled terrain material + visible seam**, smooth low-frequency heightfield | `Tools/world-generator/make_landing_basin.py` → `SM_BasinTerrain`; `/Game/Materials/M_Terrain` (+ WIP `M_Terrain`/`M_*_Tex`) | Flat repetitive brown ground; no close-up detail; fake-looking rim mountains |
| R2 | **One mesh per prop type**, spawned as individual actors with uniform random placement | `Game/Source/LFWorld/Private/LFBlockoutGenerator.cpp:100-133` (70 rocks, 90 trees, 26 nodes) | Repetition stamps; no LOD/instancing/wind; high actor count; no ecological pattern |
| R3 | **No ground vegetation system** | Generator only spawns trees/rocks/nodes/creatures | Empty ground; no density or alien ecology |
| R4 | **Crystal/rock geometry + material are placeholder-grade** | `Art/Source/generate_assets.py` → `SM_FerriteCluster`, `SM_Rock`; `M_Crystal*` | Toys rather than geological minerals; emissive used uniformly |
| R5 | **Atmosphere/lighting not art-directed** | `LFDayCycle.cpp` (sun/fog only); map light/fog; no PPV; `DefaultEngine.ini` has **no renderer section** | Flat haze, weak depth, no grade, no cinematic vs gameplay split |
| R6 | **No distant geography / water / ruins** | Basin mesh rim only; no water actor; sites are logic actors | World feels like a small diorama, not a vast alien frontier |
| R7 | **Blockout character/creatures/props** | `SM_Explorer`, `SM_Grazer`, `SM_Predator`, `SM_Workbench`, `SM_VendorTerminal` (procedural FBX) | Player-facing subjects read as prototypes |
| R8 | **Dev HUD styling** | `Game/Source/LFGameplay/Private/LFLandingHUD.cpp`, `LFGameHUDWidget.cpp`, `LF*Widget.cpp` (all C++ UMG) | Functional but not premium sci-fi |
| R9 | **No measured GPU/frame budget for the new art** | Only older `-nullrhi` CPU numbers + one rendered harness (AC power) | Performance claims cannot be made without new measurements |

### Architectural reality (important for planning)

The playable world is **not** a UE Landscape / World Partition / Foliage scene. It is a ~960 m code-generated static-mesh heightfield plus **server-authoritative C++ deterministic scatter** (seed 1337), deliberately built this way for headless tests, replication and the 29-gate QA harness. The owner chose (2026-12-31) to **evolve this pipeline rather than perform a risky Landscape/World-Partition migration**. Therefore "Landscape material / foliage system" requirements are delivered as:

- a richer generated heightfield + a **multi-layer, slope/height-blended, seam-free terrain material**;
- **HISM/instanced** vegetation/rocks with per-instance variation, wind and ecological clustering;
- engine SkyAtmosphere/VolumetricCloud/height fog + a graded post pipeline;
- optional real Landscape visual layer only if a later hybrid pass is approved.

---

## 4. The leverage: a real, reproducible art pipeline already exists

```
Art/Source/generate_assets.py      Blender/bpy-style procedural meshes -> Art/Source/fbx/SM_*.fbx
Art/Source/generate_textures.py    PIL/numpy tiling textures          -> Art/Source/textures/T_*.png
Tools/world-generator/make_landing_basin.py  terrain heightfield FBX (SM_BasinTerrain)
Art/Source/import_assets.py        headless UnrealEditor-Cmd Python import -> /Game/Art/...
Game/Source/LFWorld/...            deterministic runtime scatter + day cycle
Game/Source/LFGameplay/.../LFVisualCapture.cpp  -lfvisualqa -> 20 LFQA_*.png
Game/Source/LFWorld/.../LFArtCapture.cpp        -lfartqa    -> 10 LFART_*.png (this overhaul)
```

Proven QA launch form (from `Tools/build-tools/package_windows.ps1`):
`LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -unattended -nosplash`

Build helper: `Tools/build-tools/build.ps1 -Target Game` (mutex-aware; refuses while the game/editor/compiler is running).

---

## 5. Machine and performance context

- i7-240H (10c/16t) · 24 GB RAM · **RTX 5050 Laptop, 8 GB VRAM** · Windows 11 · 455 GB free.
- Rendered harness on AC power (2026-12-31 early): server ~5.2–10.7 ms, clients ~6.8–9.7 ms, ~0.2% frames >33 ms (older exe). On **battery** the same build measured 40–70 ms client frame times — power state, not art, dominated. All new perf measurements must be on **AC power** and report power state.
- 8 GB VRAM is the binding constraint for 4K textures, dense Nanite foliage and real-time sky capture; target 1080p/1440p-class output with 2K-ish hero textures and streamed 1K detail.

---

## 6. Constraints and coordination (this is a shared, active tree)

- A second agent harness is actively executing the same visual mission in this working tree (observed: terrain generator edit 15:38, map save 15:39, QA run 15:40–15:41, `LFBlockoutGenerator.cpp` 15:54, `LFDayCycle.*` 15:48/16:06, editor commandlet ~16:2x).
- Agreed operating mode (owner decision): **parallel lanes + build/process checks + distinct `LFART_` prefix; never overwrite `LFQA` evidence; never commit the other agent's WIP.**
- This lane's changes are **new files only** until verified:
  - `Game/Source/LFWorld/Public/LFArtDirectionSubsystem.h`
  - `Game/Source/LFWorld/Private/LFArtDirectionSubsystem.cpp`
  - `Game/Source/LFWorld/Public/LFArtCapture.h`
  - `Game/Source/LFWorld/Private/LFArtCapture.cpp`
  - docs under `Documentation/VISUAL_OVERHAUL/`.
- No secrets, no `.env`, no destructive git, no direct `main` commits. Local build/run/screenshot is pre-authorised by the mission; paid assets/deploys remain owner-approved.

---

## 7. Prioritized transformation order (mapped to mission §22)

| Wave | Focus | Lane | Verification |
|---|---|---|---|
| **W1 (this lane)** | Post grade + exposure/AO/bloom/vignette (gameplay + cinematic), renderer cvar/scalability pass, `LFART` gallery + time-of-day captures, audit/art-bible/provenance | Art-direction lane (new files) | Game build green; 10 LFART frames inspected vs baseline |
| **W2 (shared/world)** | Seam-free multi-layer terrain material + richer heightfield; HISM vegetation with wind/clustering + grass/ferns; rock/crystal geometry+material upgrade | World-art lane (generators) — coordinate, do not double-edit | LFART wide/close frames; collision/spawn/29-gate still green |
| **W3** | Distant ranges/landmarks, water, weather/Niagara, ruins/POI dressing, environmental storytelling | World + VFX | LFART vista/weather set |
| **W4** | Character/creature material+mesh+animation polish; camera/composition | Characters/camera | LFART character shots; gameplay feel pass |
| **W5** | Premium C++ UMG HUD restyle (all panels), accessibility, controller | UI lane | LFQA_06..20 + LFART HUD shots |
| **W6** | Low/Med/High/Epic presets, GPU/CPU/mem/draw-call profiling, regression gallery sign-off | Perf lane | Profiling report + measured frame times |

W1 is intentionally the lighting/grade/verification backbone: it makes every W2+ asset improvement read better and gives the whole overhaul a real before/after gallery.
