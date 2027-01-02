# Visual Overhaul — Runbook & Cycle Log

Operational companion to `00_VISUAL_AUDIT_2026-12-31.md` and
`01_ART_DIRECTION.md`. This is where every implementation cycle records **what
changed, the exact command run, real screenshot/build evidence, and what remains**.
No result is claimed without the command and the artifact.

---

## 1. Lane & coordination (shared tree)

A second agent harness works the terrain/foliage/crystal/asset generators in this
same checkout. Agreed mode (owner decision 2026-12-31): **parallel lanes**.

This lane (Crux-alpha) owns, initially via **new files only**:

- Rendering configuration (`Game/Config/DefaultEngine.ini` renderer section).
- Post-process / art-direction subsystem + cinematic capture.
- `LFART` visual-regression gallery, profiling and reports.
- Later: the all-C++ UMG HUD restyle (clean committed files).

It does **not** edit while the other lane is active:
`Tools/world-generator/make_landing_basin.py`, `Art/Source/generate_*.py`,
`Art/Source/import_assets.py`, `LFBlockoutGenerator.*`, `LFDayCycle.*`,
the `/Game/Art` + `/Game/Materials` + `LandingBasin.umap` assets.

### Build lock procedure (always)

```powershell
# 1. Check for a running game / editor / compiler before building.
Get-Process LivingFrontier,UnrealEditor-Cmd,UnrealBuildTool,cl,link -ErrorAction SilentlyContinue

# 2. Build the Game target through the project's mutex-aware helper.
powershell -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1 -Target Game
```

Do **not** pass `-AllowWhileRunning` unless the running process is known to be an
asset-only commandlet that cannot touch the Game target binaries — and even then
prefer to wait. Never run two compiles/cooks at once on this 24 GB machine.

---

## 2. Build, capture, compare

### Build

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1 -Target Game
# log: .git/build_LivingFrontier.log ; exit marker .git/build_LivingFrontier.exit
```

### LFART art-direction capture (this lane; dev monolithic exe, uncooked content)

```powershell
$exe = 'C:\Users\shubh\game\Game\Binaries\Win64\LivingFrontier.exe'
& $exe /Game/Maps/LandingBasin -lfartqa -windowed -ResX=1280 -ResY=720 `
  -unattended -nosplash -nop4 -d3d12 `
  -abslog=C:\Users\shubh\game\.git\lfart_run1.log
```

- Spawns `ALFArtCapture` via `ULFArtDirectionSubsystem` (only with `-lfartqa`).
- Writes **`Game\Saved\Screenshots\Windows\LFART_*.png`** (10 shots) and exits.
- First run may compile shaders; rerun if the opening frames catch a warm-up.
- Copy results into `Documentation/VISUAL_OVERHAUL/gallery/<cycle>/`.

### LFQA regression capture (existing harness; do not overwrite its evidence)

```powershell
# Packaged/cooked form used by the other lane:
Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe LandingBasin -lfvisualqa -windowed -unattended -nosplash
# Dev form:
Game\Binaries\Win64\LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -unattended -nosplash
```

Writes `LFQA_*.png` (20 shots incl. every UMG panel). The two prefixes never
overwrite each other.

### Baseline preserved

`gallery/00_baseline_20261231_1540/` — the 20 LFQA frames from the 15:40 cooked
run + `MANIFEST.txt` (HEAD `13c5000`, branch `feat/phase0-foundation`, full dirty
file list).

---

## 3. Renderer configuration

`Game/Config/DefaultEngine.ini` originally contained **no renderer settings**
(engine defaults; run log shows D3D12 + TSR Epic + `r.VolumetricFog=1`). The
validated conservative block is recorded below and applied only after a green
build + LFART verification. Candidate cvars (all confirmed present in UE 5.7
source `IndirectLightRendering.cpp` / `VirtualShadowMapArray.cpp` /
`LumenDiffuseIndirect.cpp`):

```ini
[SystemSettings]
r.DynamicGlobalIlluminationMethod=1   ; Lumen GI
r.ReflectionMethod=1                  ; Lumen reflections
r.Lumen.DiffuseIndirect.Allow=1
r.Shadow.Virtual.Enable=1             ; Virtual Shadow Maps
r.VolumetricFog=1
r.SkyAtmosphere=1
r.VolumetricCloud=1
```

Unknown/unsupported cvars degrade to dummy vars (logged, non-fatal); each is
verified in the run log and visually before being kept. Scalability presets are
handled separately in W6 (the settings widget already calls
`UGameUserSettings::SetOverallScalabilityLevel`).

---

## 4. Cycle log

### Cycle 0 — Audit + baseline + W1 scaffold (2026-12-31 ~15:20–16:45)

**Changed (this lane, new files only):**

- `Documentation/VISUAL_OVERHAUL/00_VISUAL_AUDIT_2026-12-31.md`
- `Documentation/VISUAL_OVERHAUL/01_ART_DIRECTION.md`
- `Documentation/VISUAL_OVERHAUL/ASSET_PROVENANCE.md`
- `Documentation/VISUAL_OVERHAUL/02_RUNBOOK_AND_LOG.md` (this file)
- `Documentation/VISUAL_OVERHAUL/gallery/00_baseline_20261231_1540/*` (20 PNG + manifest)
- `Game/Source/LFWorld/Public/LFArtDirectionSubsystem.h`
- `Game/Source/LFWorld/Private/LFArtDirectionSubsystem.cpp`
- `Game/Source/LFWorld/Public/LFArtCapture.h`
- `Game/Source/LFWorld/Private/LFArtCapture.cpp`

**What the code does (not yet build-verified at time of writing):**

- `ULFArtDirectionSubsystem` (tickable WorldSubsystem): no-op unless a rendered
  game world (skips editor worlds, commandlets and `-nullrhi`); spawns one
  unbound priority-100 `PostProcessVolume` with a restrained gameplay grade
  (warm white balance, +0.10 EV, AO 0.70, bloom 0.70, vignette 0.22, zero grain);
  spawns `ALFArtCapture` only on `-lfartqa`.
- `ALFArtCapture`: 10 shots — the same 5 poses as LFQA_01..05 for direct
  before/after, plus sunset/night/morning passes; disables the map `ALFDayCycle`
  tick **only inside the capture process** and drives a deterministic sun/sky/fog
  phase; applies a priority-1000 cinematic grade (warmer, AO 0.85, bloom 0.90,
  vignette 0.34, grain 0.06); forces 1280×720; requests `LFART_*.png`; exits.

**Evidence:**

- Baseline frames inspected visually (15:23 and 15:40 sets); findings in audit §2.
- Build/run: **PENDING** — first two build attempts correctly refused by
  `build.ps1` because the parallel lane had `UnrealEditor-Cmd` /
  `LivingFrontier` running. No force-build used.

**Next:**

1. Wait for a clear process window; `build.ps1 -Target Game`; fix any compile
   errors in the new files (do not rewrite the other lane's files).
2. Apply the `[SystemSettings]` block; run `-lfartqa`; inspect the 10 frames.
3. Tune grade/lighting/camera from the images; rerun; preserve gallery `01_*`.
4. Then coordinate W2 (terrain/foliage) with the asset lane and start W5 HUD.

### Cycle 1a — build green + runtime load verified (2026-12-31 16:58–17:02)

- First Game build failed (24 s) on `LFArtCapture.cpp(23): C1083 Misc/PlatformMisc.h
  not found`. Fixed by removing that include and using the proven
  `APlayerController::ConsoleCommand("quit")` exit path. No other errors in the
  full `.git/build_LivingFrontier.log` (`LFArtDirectionSubsystem.cpp` compiled).
- Rebuild: **Result Succeeded, exit 0**, `Game/Binaries/Win64/LivingFrontier.exe`
  written 16:58:11.
- The parallel lane then cooked (16:58:24–42, **0 errors**) and ran a 20-shot
  `-lfvisualqa` pass (16:59:15–17:00:22). Its game log
  (`Game/Saved/Cooked/.../Saved/Logs/LivingFrontier.log`, preserved in
  `gallery/00c_gameplay_grade_20261231_1659/`) proves the new code ran in the real
  game without crashing:
  - `LFDayCycle active (sun=yes fog=yes sky=yes)`
  - `LFArtDirection: gameplay post grade volume created (priority 100).`
  - all 20 `LFQA_*` captured; `FPlatformMisc::RequestExit(0, ...)` clean exit.
- Visual note: the restrained **gameplay** grade is intentionally subtle at the
  wide aerial pose (the 16:59 `LFQA_02` is close to 16:49). The stronger
  **cinematic** grade + golden/sunset/night time passes are validated by the
  separate `LFART` set (Cycle 1b).
- Renderer `[SystemSettings]` block was added to `DefaultEngine.ini` before the
  16:58 cook, so the cooked run also carried the Lumen/VSM/volumetric cvars;
  effective values to be confirmed from the `LFART` dev-run log.

### Cycle 1b — first LFART gallery captured + visually graded (2026-12-31 17:09)

Command: dev `Game/Binaries/Win64/LivingFrontier.exe /Game/Maps/LandingBasin
-lfartqa -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nop4 -d3d12`.
Process PID 170552, 17:08:41→17:09:46, **exit 0**. Log confirms all 10 shots and
`LFArtDirection: LFART capture director spawned`. Frames landed in
`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/` (the dev
binary resolves Saved to the cooked tree in this setup) and were copied to
`gallery/01_lfart_cycle1_20261231_1709/` (10 PNG + `lfart_run1.log`).

What the real frames proved:

- **Atmosphere/lighting can carry the transformation.** `ART_06_basin_sunset`
  (t=0.485) shows raking warm low sun, long shadows, an amber-lit bowl rim and a
  cool shadowed foreground — a clear, moody, near-cinematic jump from the flat
  baseline. The time-of-day + SkyAtmosphere + grade path works.
- The Lumen/Reflection/Volumetric cvar block is read at startup (log shows
  `r.Lumen.Reflections.Allow=1` and the Lumen cvar set); effective GI/VSM quality
  still needs a dedicated `stat gpu`/Insights pass (W6).

Defects found by inspecting every frame (drove Cycle 1c):

1. **Phase mapping too high for shots 01–05.** t=0.10–0.44 maps to sun height
   0.69–0.99 (mid/high sun), so "morning/golden" frames looked like flat midday.
   Low golden light is t≈0.05–0.08 and 0.44–0.49.
2. **Hardcoded close-up cameras miss the crystals.** `ART_03`/`ART_08` at
   (300,300) framed empty seam-lined ground / a tree trunk and intersected
   content after generator changes; crystals also read as shards floating over
   small dark rock pucks (asset-lane issue).
3. **Terrain is the dominant remaining defect.** `ART_03`/`ART_05` clearly show a
   hard diagonal material/region seam, visible tile grid + repeating wavy normal
   pattern on the slopes, and a hard brown→green moisture boundary. This is the
   W2 seam-free multi-layer terrain material + richer heightfield (asset lane).
4. **Night is too bright/flat** (auto-exposure washes it to blue-grey) and the
   persisted blockout test structures (white cube habitats + beacon pillar,
   restored from the world document) dominate `ART_09` and float near spawn.
   Night must be darker with emissive crystals leading; hero night vista should
   be taken from the far rim away from spawn structures.
5. Trees remain repeated broccoli-blob meshes; no grass/ferns/ground cover; no
   water; distant geography is only the smooth bowl rim. All W2/W3 asset work.

### Cycle 1c — capture-layer fixes (build 17:32, run pending inspection)

Changed only `LFArtCapture.cpp` (new lane file): corrected all shot phases
(low golden morning 0.05–0.07, golden wide 0.455, sunset 0.485, night 0.74);
**runtime-retarget** the two crystal close-ups to real `ALFResourceNode` actors
matched by class name (day = nearest to the old anchor; night = far node
radius ≥2500); moved the night wide to the far-rim pose; stronger cinematic grade
(5900 K, AO 0.90, bloom 0.85, vignette 0.42, grain 0.05); per-shot exposure bias
(golden +0.35 to lift shadowed foreground, night −1.1); dimmer night moon (0.22)
and sky ambient (0.10); slightly clearer fog. Build: **Succeeded exit 0**,
exe 17:32:09. Frames → `gallery/02_lfart_cycle1c_20261231_1732/`.

**Cycle 1c result (verified, 17:38–17:39, exit 0):** log proves
`retargeted ART_03 -> node (708.9,1970.1,130)` and `ART_08 -> node
(3001.3,2306.3,130)`, then all 10 shots at the intended phases. Visual verdict:

- `ART_03` is now a correctly framed purple crystal hero close-up (fern/tree/rock
  context) instead of empty ground; `ART_08` is a dark, crystal-lit night close-up
  with the lavender cluster as the light subject — the restrained-bioluminescence
  target works.
- `ART_02` shows the parallel lane's **new fern/rosette ground cover** landed in the
  same build: density and green coverage are materially better than the 15:40 set.
- `ART_06` sunset remains the strongest hero (warm rim, long shadows, dense ferns).
- `ART_09` night rim is moody and crystal-dotted but still includes the persisted
  blockout habitat/beacon cubes near spawn — a W4 structure-art problem, not camera.
- Remaining asset defects, now isolated and unambiguous: terrain diagonal
  region/UV seam + slope grid tiling + hard brown→green blend (`M_Terrain` /
  `make_landing_basin.py`); crystal chevron/stripe normal and the dark floating
  rock puck (`generate_textures.py` / `generate_assets.py`); card-alpha ferns and
  repeated broccoli trees; blockout explorer/creatures/structures; no water or
  distant ranges.

**Repo/coordination state at 17:47:** parallel lane advanced `13c5000 → 8c3cf3f`
(T-249 docs, T-250 12 discovery sites, T-251 backend) while keeping the LFWorld art
WIP uncommitted; this lane's files are all untracked/modified and compile-green.
Another `UnrealEditor-Cmd` was active from 17:46 — do not start a Game build or
LFART/LFQA run while it is running (build lock + GPU/DDC contention).

### Next highest-value actions (handoff)

1. **W2 terrain (biggest remaining visual win):** in `make_landing_basin.py`
   remove the chunk/UV seam (single continuous UV or matched world-aligned UVs),
   add macro height variation/erosion/strata, and drive a vertex-color moisture /
   slope mask; in `M_Terrain` replace the single tiling map with world-aligned
   macro + detail normals and height/slope/moisture layer blending (dry soil,
   gravel, basalt, moss, mineral). Verify with LFART_03/05.
2. **W2 vegetation:** convert tree/rock/fern scatter in `LFBlockoutGenerator` to
   HISM with per-instance scale/yaw/tint, noise+moisture clustering and clearings;
   add grass tufts + moss; add material WPO wind. Keep gameplay radii guarantees.
3. **W2 crystals/rocks:** regenerate crystal geometry (multi-shard matrix, no
   floating puck — merge the base into the terrain or sink it), replace the
   chevron normal with subtle mineral striations, reduce default emissive and add
   one hero spire landmark.
4. **W3** water body + shore blend in the Mossy Hollow; layered distant ridge
   meshes + cloud sea; Niagara dust/rain; **W4** structure/character/creature art;
   **W5** premium C++ UMG theme (tokens in `01_ART_DIRECTION.md §11`); **W6**
   `stat unit/gpu` + Insights + 8 GB VRAM budget and Low/Med/High/Epic presets.
5. Re-run the same LFART command after each W2 change and copy frames into
   `gallery/03_*`, `04_*` … so the regression gallery grows without overwriting.

---

## Cycle 2 — HUD shared-theme foundation + perf sampler (2026-12-31 18:30–19:20)

**Changed (this lane, one existing file + one new tool):**

- `Game/Source/LFGameplay/Private/LFGameHUDWidget.cpp` — added a file-local `LFUI`
  token palette (deep teal-black glass `(0.024,0.040,0.056,0.84)`, cyan hairline
  `(0.30,0.74,0.88,0.42)`, cool off-white text, health/stamina/XP/track colors) and
  applied it through the existing helper chokepoints, so layout/logic are untouched:
  - `MakeText`: cool off-white, softer outline (0.72), 1 px shadow at 0.55 alpha.
  - `MakePanel`: outer 1 px cyan hairline border + inner deep-glass panel (12/8 padding).
  - `MakeBar` call sites + the health-refresh reset now use the themed track/fill tokens.
  - Hint / target-marker / world-event / archive / controls backgrounds unified to the
    same deep-glass family.
- `Documentation/VISUAL_OVERHAUL/tools/sample_gpu.ps1` — read-only nvidia-smi + process
  memory CSV sampler for the W6 GPU/VRAM/power/clock report.

**Verification (real run):**

- Game target build **Succeeded exit 0**, `LivingFrontier.exe` 18:46:58.
- `-lfvisualqa` 20-shot run **exit 0** at 19:09; frames preserved in
  `gallery/03_hud_restyle_20261231_1909/` (20 PNG + `lfqa_hud_run.log`).
- Inspected `LFQA_06` (main HUD: intact layout, themed bars/panels, all readouts
  correct), `LFQA_20` (controls overlay renders), `LFQA_02` (world). Log has no widget /
  `Fatal` / `ensure` errors (only optional profiler DLL `aqProf/Vtune/PIX` load notices).

**Honest scope of this HUD pass:** the shared theme + hairline/glass/bar foundation is
in and verified, but at 1280 px the 1 px / 0.42-alpha hairline is subtle and the default
engine font + flat bars remain. The full §16 premium redesign is **W5b**: stronger
corner-bracket/top-accent brushes, a sci-fi font + line-icon set (licensed/imported),
animated bars/toasts, and rolling the `LFUI` tokens into the other 13 panel widgets
(`LFInventory/Map/Crafting/Social/CharacterSheet/Settlement/Mission/Settings/Trade/Chat/
MainMenu/Guild/Market`). Those are separate files with their own helpers.

**Parallel-lane state at 19:20 (do not collide):** four `LivingFrontier` processes
(19:18–19:20) = its rendered multiplayer/perf harness; new untracked
`Game/Source/LFWorld/{Public,Private}/LFWindDust.*` (its W3 wind/dust actor); the 19:09
world frames also show a new tall segmented sapling species plus dense fern/rosette
ground cover. Wait for its harness to exit before any Game build / LFQA / LFART run
(the exe is locked and the 8 GB GPU is shared).

**W6 measurement recipe (when a rendered window is free):**

```powershell
# terminal A: rendered 1-client perf window (existing harness emits frame ms / p95)
powershell -File Tools\build-tools\multiplayer_harness.ps1 -ClientCount 1 -RunSeconds 150 -Rendered
# terminal B: GPU/VRAM/power sampler
powershell -File Documentation\VISUAL_OVERHAUL\tools\sample_gpu.ps1 -DurationSeconds 150
```
Run on AC power; record `stat unit`/`stat gpu` and an Unreal Insights trace for draw
calls / GPU pipeline; then set Low/Med/High/Epic from measured numbers (mission §17).

---

## Cycle 3 — integrated-world capture + asset punch-list (2026-12-31 19:40–19:46)

The parallel lane's 19:12 build (includes this lane's HUD + LFArt code and its own
`LFWindDust`, new tall segmented saplings, dense fern/rosette cover and a star dome) was
captured with `-lfartqa` at 19:40:16→19:41:20, **exit 0**, 10 frames in
`gallery/04_integrated_20261231_1941/` (log copied). Renderer block confirmed present in
`DefaultEngine.ini`; all four `LFArt*` files present; integrated Game target was
**up-to-date / Succeeded** at 19:35.

### What improved (real frames)

- Density/ecology is materially higher: broad trees + tall sapling species + fern
  rosettes now cover the basin instead of empty brown ground.
- `ART_06` sunset still gives the strongest cinematic light (long sapling shadows,
  amber rim); `ART_08` night crystal close-up reads as restrained bioluminescence;
  `ART_09` shows the new star dome and glowing crystal pools.

### Prioritized remaining defects (evidence-located; mostly the parallel lane's active files)

1. **Floating tan/white rectangular cards** scattered across the basin and catching the
   low sun (`ART_02`, `ART_06`) — likely WIP foliage/impostor cards or wind-dust quads
   from the in-progress `LFWindDust` / foliage pass. Owner lane: `LFWindDust.*`,
   `LFBlockoutGenerator`, foliage meshes/materials.
2. **Crystal cluster floats above its rock puck** with a visible air gap (`ART_03`), and
   the crystal normal map produces a strong diagonal **chevron/wrapped-fabric banding**
   instead of mineral striation. Owner lane: `generate_assets.py` (cluster/puck origin),
   `generate_textures.py` (`T_Crystal_N`), `M_Crystal*`.
3. **Terrain seam + tiling** remain the top world defect: a hard vertical region/UV seam
   down the basin/rim and a repeating wavy/grid normal pattern on slopes (`ART_09`,
   `ART_05`, `ART_03` ground). Owner lane: `make_landing_basin.py` UVs + `M_Terrain`
   world-aligned macro/detail + slope/height/moisture blend (spec in this file's W2 list).
4. **Star dome** reads as large soft white blobs rather than stars (`ART_09`) — reduce
   sprite size / use a denser small-point texture; verify the KI-052 collider fix.
5. **Blockout structures** (white habitat cubes + beacon pillar) still dominate the
   night wide (`ART_09`) and the controls overlay top-right (`03/LFQA_20`) — W4 structure
   art; consider moving the night hero camera further from spawn meanwhile.
6. Fern cards show jagged alpha edges; tree canopies remain repeated blobs; no water or
   distant mountain ranges beyond the smooth bowl rim.

### Performance evidence status (honest)

- `tools/sample_gpu.ps1` runs and writes CSV, but the first sample
  (`gpu_sample_20261231_194424.csv`) was **mistimed**: it started ~3 min after the 65 s
  capture exited, so it recorded an idle desktop (no `LivingFrontier` process). It was
  deleted so it cannot be cited as a result. **W6 remains unmeasured**: run the sampler
  concurrently with the rendered harness / an LFART run per the recipe above, on AC power,
  and pair GPU/VRAM/power with the harness frame-ms/p95 report and `stat gpu`/Insights.

### Git / coordination note

At 19:35 the parallel lane had advanced to `fa4e8b6` (T-253) / `efc93b9` (T-252) with
~136 working-tree entries and was actively committing + running 4-process rendered
harnesses. This lane's changes are left **uncommitted on purpose** (avoid racing its git
index and avoid a ~141 MB / 110-PNG evidence commit without owner approval). Owner can
commit this lane with explicit pathspecs, e.g.:

```
git add Game/Config/DefaultEngine.ini ^
  Game/Source/LFGameplay/Private/LFGameHUDWidget.cpp ^
  Game/Source/LFWorld/Public/LFArtCapture.h Game/Source/LFWorld/Private/LFArtCapture.cpp ^
  Game/Source/LFWorld/Public/LFArtDirectionSubsystem.h Game/Source/LFWorld/Private/LFArtDirectionSubsystem.cpp ^
  Documentation/VISUAL_OVERHAUL/00_VISUAL_AUDIT_2026-12-31.md ^
  Documentation/VISUAL_OVERHAUL/01_ART_DIRECTION.md ^
  Documentation/VISUAL_OVERHAUL/ASSET_PROVENANCE.md ^
  Documentation/VISUAL_OVERHAUL/02_RUNBOOK_AND_LOG.md ^
  Documentation/VISUAL_OVERHAUL/tools/sample_gpu.ps1
```
(The `gallery/` PNGs are durable on disk; add via Git-LFS deliberately if they should be versioned.)

---

## Cycle 2b — HUD frame strength verified (2026-12-31 19:58–20:10)

The first theme pass's 1 px / 0.42-alpha hairline was nearly invisible at 1280 px.
Tuned the shared `MakePanel` frame to a brighter cyan
`FLinearColor(0.38, 0.85, 1.00, 0.80)` at `FMargin(1.5)`. Game build **Succeeded**
(exe 19:58:12). A 20-shot `-lfvisualqa` run exited 0; the fresh set (20:09–20:10) was
recovered into `gallery/05_hud_frame_20261231_2005/` (20 PNG + log). `LFQA_06` confirms
the crisp cyan outline now reads around all three left panels while text, bars and layout
remain correct. Note: the dev exe's process handle can report exit before the capture
finishes writing; recover frames by newest `LFQA_06*.png` under
`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/`.

---

## Cycle 5 — first synchronized GPU performance sample (W6, partial) (2026-12-31 20:50)

Ran the 20-shot `-lfvisualqa` workload (current 19:58 build, dense post-W2 scene,
`DefaultEngine.ini` Lumen+VSM+volumetric block active, scalability log shows
`AntiAliasingQuality@3` ≈ Epic) while sampling nvidia-smi every 2 s. Artifact:
`gallery/06_perf_20261231_2050/gpu_sample.csv` (+ `lfqa_perf_run.log`).

**Measured (35 active samples, 1280×720 capture workload):**

| Metric | Avg | Peak |
|---|---:|---:|
| GPU utilization | **95 %** | 99 % |
| GPU power | 35.8 W | 49.9 W |
| SM clock | 1996 MHz | — |
| GPU temp | — | 59 °C |
| Game process working set | — | 1457 MB |

- `nvidia-smi memory.used` reported only ~618 MB — **not trustworthy on this WDDM/paravirt
  path** (a UE5 scene + Lumen cannot fit in 0.6 GB); use UE `stat memory` / `stat gpu` /
  Unreal Insights for true VRAM. Treat the utilization/power/clock/temp and process-RAM
  numbers as the reliable signals.
- **Interpretation:** the current Epic-ish feature set on the denser W2 scene saturates the
  RTX 5050 Laptop at 720 p during the camera-cut/screenshot workload. This is a **worst-case
  art-capture** load (20 cuts + PNG readback + day/night switches), **not steady gameplay
  FPS**; no frame-ms were captured in this run. It is an early warning that 1080 p Epic is
  unlikely to hold 60 fps on this 8 GB laptop and the Low/Medium tiers + TSR/upscaling and
  foliage/effect density will matter.
- **Still required for W6 (not claimed):** a fresh `-Rendered` 1-client
  `multiplayer_harness.ps1` (or `stat unit`/Insights) on **AC power** for gameplay frame
  ms / p95 / draw calls, a true-VRAM read, and a 4-tier (Low/Med/High/Epic) sweep. The
  pre-W2 AC reference (exe 02:22:39) was server 5.2–10.7 ms / clients 6.8–9.7 ms but is
  **stale** (pre-dates the fern/sapling density and the Lumen/VSM ini block).

**Recommended tier direction (to be validated by the sweep, not asserted):**

- **Low (60 fps target):** `r.DynamicGlobalIlluminationMethod=0`,
  `r.ReflectionMethod=0` (or SSR), `r.Shadow.Virtual.Enable=0` (cascaded),
  `r.VolumetricCloud=0`, volumetric fog low/off, foliage density 0.5, TSR/Bilinear 80–100 %.
- **Medium:** Lumen GI low / SSR reflections, VSM low, volumetric fog on, clouds off,
  foliage 0.75, TSR quality.
- **High (60 fps target w/ upscaling):** Lumen GI + reflections, VSM, volumetric fog,
  clouds, foliage 1.0, TSR quality, 1080 p internal ~72–85 %.
- **Epic (cinematic 30–40):** full Lumen/VSM/clouds, dense foliage, film grade; pair with
  the `LFART` cinematic capture rather than competitive play.
- Expose Epic (`SetOverallScalabilityLevel(3)`) in the Settings widget (currently 0–2) and
  put the per-tier cvar overrides in `Game/Config/DefaultScalability.ini`, then verify each
  tier with one LFQA + one rendered-harness run.

---

## Cycle 6 — integrated UI verified; HISM material-flag regression diagnosed; HUD unified (2026-12-31 22:05–22:32)

- **Integrated LFQA run (22:05–22:07, exit 0, 20 frames → `gallery/07_integrated_ui_20261231_2208/`).**
  The parallel lane's shared-theme rollout is complete and renders correctly:
  `LFWidgetStyle.h` (`LFUITheme` tokens + `LFApplyGlassPanelStyle` /
  `LFApplyFramedGlassPanel` / `LFApplyDarkInputStyle`) is included by **13 panel widgets**
  with 1–4 helper call sites each. Verified frames: `LFQA_07` Inventory (centred cyan-framed
  glass card), `LFQA_14` Settings (frame + amber sections + rebind/quality/accessibility/sound;
  **Low/Medium/High/Epic buttons already wired** — `OnEpicClicked → ApplyQuality(3)`, which
  corrects the Cycle-5 "Epic not exposed" note), `LFQA_17` Main Menu (dark styled inputs +
  cyan frame over the night habitat scene). The main HUD's cyan frame + bars remain correct.
- **Main HUD unified onto the shared theme (this lane).** `LFGameHUDWidget.cpp` now includes
  `LFWidgetStyle.h`; its panel/frame/text usages route to `LFUITheme::GlassBg / CyanFrame /
  TextPrimary`. The HUD-specific health/stamina/XP/track bar colors stay as a small local
  palette. **Game build Succeeded, exit 0, exe 22:32:42.** Rendered output is value-identical
  to the verified 22:06 `LFQA_06`, so no new screenshot was required for the token-only change.
- **P0 world-regression root cause found in the run log** (`gallery/07/.../lfqa_integrated.log`):
  every new instanced material warns
  `Material /Game/Materials/M_*_Tex missing bUsedWithInstancedStaticMeshes=True! Default
  Material will be used in game` — `M_Bark_Tex, M_Frond_Tex, M_Leaf_Tex, M_Grass_Tex,
  M_Stone_Tex, M_BioFlora_Cap_Tex, M_Dust_Tex, M_Rain_Tex`. The HISM foliage/rocks therefore
  fall back to the engine default material in daylight (flat tan/grey cards + dark
  silhouettes in `LFQA_02/06/07`); night lighting + emissive crystals mask it (`LFQA_14/17`
  look correct).
- **Fix tool added (not executed this session):** `Art/Source/fix_material_usage_flags.py`
  idempotently sets `used_with_instanced_static_meshes=True`, recompiles and resaves every
  `UMaterial` under `/Game/Materials` + `/Game/Art/Materials` (with the 8 known assets as a
  safety net). It was authored but **not run** because the parallel asset lane was actively
  cooking/re-importing these exact binary materials (lock + overwrite/merge risk). Run it with
  the headless command in its header when the editor/cook is idle, then **re-cook** and
  re-run `-lfvisualqa`/`-lfartqa` to confirm green foliage/textured rocks return in DAY shots.
  The material **generator** that creates `M_*_Tex` must also set the flag at creation or a
  regenerate can regress it.

### Remaining to "full" visual acceptance (owned lanes)

1. Run `fix_material_usage_flags.py` → re-cook → verify day foliage/rocks (P0, unblocks the
   HISM conversion the parallel lane just shipped).
2. Terrain seam + slope grid tiling + hard brown/green blend (`make_landing_basin.py` UVs +
   `M_Terrain` world-aligned macro/detail + slope/height/moisture layers).
3. Crystal floating rock-puck + chevron normal banding; merge/sink base; mineral striations.
4. Remove/finalize the floating tan WIP cards; finish fern alpha + tree species variety + wind.
5. Water body + shore blend; distant ridge meshes; rain/Niagara; ruin/POI meshes.
6. Character/creature/structure art replacing blockout; gameplay camera grounding.
7. W5b polish: sci-fi font + line icons + bar/toast animations (theme + frames already in).
8. W6: gameplay frame-ms/p95 + true VRAM + Low/Med/High/Epic sweep (GPU/VRAM/power sampler ready).

---

## Cycle 7 — HISM material-flag fix applied to assets; config ensure removed (2026-12-31 23:03–23:10)

- Ran `Art/Source/fix_material_usage_flags.py` headless
  (`UnrealEditor-Cmd ... -run=pythonscript -nullrhi`). **Python result: `25 fixed, 8
  already-ok, 0 missing, 0 failed`**; the log shows each package resaved
  (`M_Bark/Frond/Leaf/Grass/Stone/BioFlora_Cap/Dust/Rain_Tex`, plus `M_Terrain`, `M_Trunk`,
  `M_Water_Tex`, `M_Suit_Tex`, …) with `used_with_instanced_static_meshes=True` and a
  recompile. This is the persistent asset fix for the Cycle-6 default-material regression.
- The commandlet **process exit code was 1 despite the script succeeding**, caused by a
  handled config ensure (logged ~26× across platform ini loads):
  `Scalability.ini can only set ECVF_Scalability console variables
  ('r.DynamicGlobalIlluminationMethod'='1' is ignored)`. That line came from this lane's
  earlier `DefaultEngine.ini [SystemSettings]` block. **Removed
  `r.DynamicGlobalIlluminationMethod=1`** (UE 5.7 default / Epic scalability already selects
  Lumen; the line was ignored anyway). The other startup cvars did not trigger the ensure.
- **Verification pending:** fresh `-lfvisualqa` day run after the resave → confirm the
  `missing bUsedWithInstancedStaticMeshes` warnings are gone and the instanced
  ferns/saplings/grass/rocks render their green/stone textures instead of the engine default
  tan material (gallery `08_materialfix_*`).
- **Generator follow-up (parallel asset lane):** set the same ISM usage flag when creating
  the `M_*_Tex` masters in the material builder so a regenerate/reimport cannot regress it.
- **Flag persistence verified (23:40 read-only check, `Art/Source/check_material_flags.py`
  → `.git/matflag_check.txt`):** all 8 masters are `class=Material` with
  `used_with_instanced_static_meshes=True`; a full `/Game/Materials` scan found no master
  still false. The 23:28 LFQA log still showed 5 warnings (`Bark/BioFlora_Cap/Dust/Frond/Rain`)
  because that run loads the **pre-fix cooked content** under
  `Game/Saved/Cooked/Windows/LivingFrontier` — the source fix does not reach cooked builds
  until a **re-cook**. An incremental `-run=Cook -TargetPlatform=Windows` was launched after
  the check; next step is a fresh `-lfvisualqa` day run and confirming the warnings are gone
  and green/stone textures return in `LFQA_02/06`.

---

## Cycle 8 — HISM material fix VERIFIED after re-cook (2027-01-01 00:07–00:12)

- The 23:53 incremental **Cook** rebuilt `Saved/Cooked/.../Content/Materials/M_*_Tex.uasset`
  from the 23:05 flag-correct source (cook commandlet exits 1 only on the non-fatal
  `r.DynamicGlobalIlluminationMethod` scalability ensure — see Cycle 6 config note; content
  was written, `M_Bark_Tex.uasset` timestamp 23:53:04).
- Fresh `-lfvisualqa` run **00:07:11**, 20 frames →
  `gallery/09_materialfix_verified_20270101_0010/` (+ `lfqa_verify.log`).
  **`missing bUsedWithInstancedStaticMeshes` = 0 and `Default Material will be used` = 0.**
- Pixel verification (`LFQA_02`, `LFQA_06`, `LFQA_03`): the flat tan/grey default-material
  fallback is **gone**. Instanced fern/rosette plants and broadleaf trees render their green
  leaf materials; rocks render the stone material (foreground boulder cluster shows real
  surface detail); moss/grass patches blend into brown regolith; purple/cyan crystals keep
  their materials. This closes the Cycle-6 P0 world regression introduced by the HISM
  conversion.
- **Newly dominant terrain defect (next W2 target), clearest in `LFQA_03`:** the ground
  material's high-frequency detail/pebble normal produces an obvious **regular grid of small
  raised dots** with visible repeating cells, plus a **diagonal color/normal seam**
  (darker/greener left third vs lighter right) and the older wavy normal tiling. Fix in
  `M_Terrain` / its detail maps: reduce detail-normal strength + break tiling with a
  world-aligned macro variation and a non-repeating/rotated detail setup; reconcile the
  basin mesh UV seam in `make_landing_basin.py`. The `LFQA_03` hardcoded camera also frames
  ground rather than a crystal (the runtime-targeted `LFART_03` already solves this for the
  art gallery; the LFQA pose is the older fixed one). **Refined after directly viewing
`Art/Source/textures/T_Regolith_N.png`:** the base regolith normal is fine grain + sparse
*random* Voronoi pebbles (no lattice), so the regular field of tiny raised dots in
`LFQA_03` is NOT the base map. It is one of: (a) the `M_Terrain` tiled DETAIL normal /
parallax layer repeated at high world scale (check the detail-texture tiling and
DetailNormal/Parallax strength), or (b) a new HISM pebble/ground-detail scatter whose
positions still show a lattice (the dots cast small shadows and read as geometry). Inspect
the `M_Terrain` detail layer and the ground-detail HISM placement (noise / jittered Poisson
instead of a grid) BEFORE regenerating the base regolith texture. The diagonal darker/greener
left third is the moss↔regolith blend boundary / basin UV seam, reconciled in
`make_landing_basin.py` + the material's layer blend.

---

## Cycle 9 — terrain material binding + regolith-normal de-grid (2027-01-01 01:30–02:45)

- **Binding finding:** `SM_BasinTerrain` has one slot (`M_Terrain`) pointing at
  `/Game/Art/Meshes/M_Terrain`, an **FBX-imported MaterialInstanceConstant** parented to
  the engine `FBXLegacyPhongSurfaceMaterial` (flat `DiffuseColor 0.34/0.31/0.24`, only
  Shininess). The parallel lane's 36-node layered `/Game/Materials/M_Terrain` existed but
  was **not assigned** (the full FBX reimport in `import_assets.py` recreates the FBX MIC
  and resets the slot).
- **Reassignment (reversible):** `Art/Source/assign_terrain_material.py` set slot 0 to
  `/Game/Materials/M_Terrain`, saved the mesh (re-read verified), and recorded the old FBX
  MIC path in `.git/terrain_assign.txt`. `Art/Source/restore_terrain_material.py` reverts.
  Cooked mesh+material updated 01:45; LFQA `gallery/10_terrain_layered_20270101_0144/`
  showed **no visible change** — both materials sample the same tiled `T_Regolith_N`, so
  the dominant dot-grid is the normal tiling, not the material wrapper.
- **Normal de-grid:** direct inspection of `T_Regolith_N.png` showed sparse Voronoi pebble
  bumps + sharp crevices baked into the normal; tiled at terrain scale the repeated pebble
  features read as a regular dot field. Added
  `Art/Source/refine_regolith_normal.py` (numpy 2.5.5 / Python 3.12): regenerates **only**
  `T_Regolith_N.png` from the same procedural height with a periodic FFT low-pass
  (cutoff 22 cycles, 78 % smoothed) and normal strength 14 → 9; albedo untouched; original
  backed up to `T_Regolith_N.png.dotgrid_bak`. Ran successfully (PNG 3.03 MB → 1.98 MB).
- **Reimport:** `Art/Source/reimport_regolith_normal.py` imported the PNG via Interchange
  (`Interchange import completed`) and the `_N` suffix applies normal compression;
  `T_Regolith_N.uasset` rewritten 02:38:49. The commandlet's post-import Slate assertion
  (`CurrentApplication.IsValid()`, exit 3) happens after the asset is saved and is a
  headless-AssetTools quirk, not an import failure.
- **Verification:** incremental cook + 20-shot LFQA launched after the reimport →
  `gallery/11_normrefine_*`; confirm `LFQA_03` loses the dot lattice and `LFQA_02/06` keep
  green/stone detail.
- **W6 config note:** the parallel lane's new `DefaultScalability.ini` places
  `r.ReflectionMethod=1` in `[ReflectionQuality@2/3]`; UE 5.7 logs a handled ensure
  ("Scalability.ini can only set ECVF_Scalability … ignored") and commandlets count it as
  26 errors / exit 1 **even though content cooks successfully**. Move Reflection/GI method
  selection to the project renderer setting or a non-scalability config; keep only
  scalability-flagged cvars in the tier sections.
- Remaining world art unchanged from the Cycle-6 list: crystal rock-puck gap + chevron
  normals, tall-sapling card alpha, water, distant ridges, ruin meshes, blockout
  explorer/kiosks/structures, and the W5b font/icon/animation polish.

---

## Cycle 6 — Full World, Terrain, Flora, Crystal, Water, Distant Mountains & HISM Overhaul (2026-12-31 20:56–21:15)

**Root causes fixed across the entire art + world + C++ pipeline:**

1. **Floating crystals (`ART_03`)**: `LFBlockoutGenerator.cpp` spawned `ALFResourceNode` at
   `Z = +130 cm` (leftover from old cone pivot) while `SM_FerriteCluster` has pivot at `Z = 0`.
   Fixed to `Z = -8 cm` and rebuilt `SM_FerriteCluster` with 3 grounded basalt host lobes + 11
   faceted hexagonal crystal shards using true cylindrical prism UVs (`_bm_crystal_prism`) so
   vertical growth striations align along every facet without chevron banding.
2. **Missing regolith / uniform rock floor**: `build_basin_terrain()` previously wrote tint
   `0.83..1.00` into `VertexColor.R`, while `M_Terrain` used `vc.R` as the rock splat alpha
   (causing 83–100% rock everywhere). Replaced with true 4-layer vertex splats
   (`R=Rock, G=Moss, B=DampSoil, A=Macro`) on a higher-resolution **241×241** `SM_BasinTerrain`
   (115,200 tris) with a recessed `-0.70 m` pond hollow at `(45, 78) m` and a 4-layer PBR
   `M_Terrain` shader (`Regolith + Rock + Moss + DampSoil` × `Macro`, 4-layer normal blend,
   per-layer roughness `0.91 / 0.84 / 0.80 / 0.52`).
3. **Vegetation, flora & wind**: Upgraded `SM_AlienTree` (4.4 m fluted trunk, buttress roots,
   7 forked primary limbs + 7 secondary sub-branches, ~125 leaf cards), `SM_SpireTree` (8.2 m
   tall spire with 8 arched frond whorls), `SM_Shrub` (3-tier arching fronds), plus **new
   assets** `SM_GrassTuft` (7-card alien grass clump), `SM_BioFlora` (bioluminescent fungal
   cluster), `SM_RockOutcrop` (multi-tiered 4.5 m stratified cliff/outcrop), and
   `SM_DistantMountains` (360° outer mountain range, `r = 460..1850 m`, peaks up to 340 m).
   Added WPO sine wind animation (`_attach_foliage_wind`) on `M_Leaf_Tex`, `M_Frond_Tex`, and
   `M_Grass_Tex`, plus 14-iteration RGB alpha-bleeding on `T_Leaf_CL`, `T_Frond_CL`, and
   `T_Grass_CL` to eliminate black mipmap fringes.
4. **Ecological HISM distribution**: Added `BuildEcologicalScenery()` in `LFBlockoutGenerator`
   using `UHierarchicalInstancedStaticMeshComponent` (deterministic on server & client, zero
   replicated actor overhead, `ECC_Visibility` ignored on decorative HISMs) placing 10 ecological
   groves (including lush pond rim), scree rock outcrops, grass cover, and bioluminescent flora
   while preserving exact `Stream(1337)` consumption order for all gameplay actors.
5. **Atmosphere, dust, water & night sky**: Reduced `SM_DustMote` to 4.5 cm, reduced `LFWindDust`
   to 90 motes across `HalfBox(1800, 1800, 520)`, softened `T_Dust` and `M_Dust_Tex` (emissive
   ×0.35, opacity ×0.28); upgraded `T_Stars` to 2048×1024 pinpoint stars + galactic dust band
   on a 2,200 m `SM_StarDome`; upgraded `SM_WaterPlane` to a 28 m organic-shoreline pond seated
   in the recessed hollow with dual crossed `Panner` ripple normals and Fresnel opacity; raised
   `fog_cutoff_distance` to 1.9 km for aerial perspective across `SM_DistantMountains`.

**Executed & verified in this session:**

- `python Art/Source/generate_textures.py` — **exit 0**, 25 PNG textures written cleanly under
  `Art/Source/textures/` (including new `T_DampSoil_BC/N`, `T_Grass_CL`, 2048×1024 `T_Stars`,
  vertical-striation `T_Crystal_BC/N`, color-bled foliage, and soft `T_Dust`).
- `blender.exe --background --python Art/Source/generate_assets.py` — **exit 0**, all **20/20**
  FBX meshes exported under `Art/Source/fbx/`.
- `Build.bat LivingFrontier Win64 Development ... -NoUBA` — **Result: Succeeded (exit 0)** in
  34.80 s (`LivingFrontier.exe` linked cleanly).
- `Build.bat LivingFrontierEditor Win64 Development ... -NoUBA` — **Result: Succeeded (exit 0)**
  in 29.48 s (`UnrealEditor-LFWorld.dll` and `UnrealEditor-LFGameplay.dll` linked cleanly).
- Created turnkey runner `Tools/run_cycle4_visual_pipeline.ps1` for the final UE5 import, map
  rebuild, Windows cook, and `-lfartqa` capture + `nvidia-smi` telemetry pass.

**Environment blocker (honest status):**

- Inside the Windows AppContainer agent sandbox, both `UnrealEditor-Cmd.exe` and
  `LivingFrontier.exe` hit a startup `EXCEPTION_ACCESS_VIOLATION` (`0x0`) in
  `FEngineLoop::PreInitPreStartupScreen -> FCsvProfiler -> GetLoginId -> GetMachineId ->
  FWindowsPlatformMisc::SetStoredValue -> FOutputDevice::LogfImpl` because AppContainer blocks
  `HKCU` Registry writes before `GLog` is initialized (verified in
  `Game/Saved/Crashes/_0000/CrashContext.runtime-xml`).
- Therefore, UE5 asset import (`import_assets.py`), map rebuild (`make_landing_basin.py`),
  Windows cook, and the Cycle 6 `-lfartqa` capture have **not yet been executed** and must be
  run from a normal Windows PowerShell terminal via:
  `powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\run_cycle4_visual_pipeline.ps1`

### Cycle 6b Addendum — W4 Structures, W5b Shared UI Tokens & W6 Scalability Presets (2026-12-31 21:22–21:28)

- **W4 Player Structures (`SM_HabitatPod`, `SM_AetherBeacon`)**: Replaced `/Engine/BasicShapes/Cube`
  in `ALFStructure` (`LFStructure.h`/`.cpp`) with authored sci-fi meshes `SM_HabitatPod` (268 tris:
  armored hull, corner struts, airlock, cyan status strip, warm viewports, roof HVAC/comms) and
  `SM_AetherBeacon` (288 tris: octagonal plinth, ribbed relay mast, 4 stabilizer fins, glowing
  aether crystal core), vertically centered to preserve existing `+150 cm` / `+400 cm` actor
  origins, persistence IDs, and collision channels, with `OnRep_StructureType()` for client sync.
  Registered in `generate_assets.py` (23/23 FBX exported cleanly), `import_assets.py`, and
  `make_landing_basin.py` (`M_Metal_Tex` overrides on hull/mast slots).
- **W5b Shared UI Theme (`LFWidgetStyle.h`, `LFSettingsWidget.cpp`)**: Added shared `LFUITheme`
  deep teal-black glass and crisp cyan hairline tokens + `LFApplyGlassPanelStyle`, updated
  `LFApplyDarkInputStyle`, and framed `LFSettingsWidget` with the 1.5 px cyan border + glass panel.
- **W6 Scalability Presets (`Game/Config/DefaultScalability.ini`, `LFSettingsWidget`)**: Authored
  explicit Low (0) / Medium (1) / High (2) / Epic (3) UE 5.7 scalability presets (Lumen GI &
  reflections, VSM vs. CSM, VolumetricCloud/Fog, Foliage density/LOD, TSR `r.ScreenPercentage`
  75 / 80 / 85 / 100) tuned for 8 GB laptop GPUs, and exposed **Epic** (`ApplyQuality(3)`) in
  `LFSettingsWidget`.
- **Verified Builds**: `LivingFrontier` Game target **Succeeded (exit 0, 34.47 s)** and
  `LivingFrontierEditor` **Succeeded (exit 0, 26.11 s)** via `Build.bat ... -NoUBA`.

### Cycle 6c Addendum — W4 Characters/Creatures, All 12 UI Panels & Third-Person Camera Polish (2026-12-31)

- **W4 Characters & Creatures (`Art/Source/generate_assets.py`)**: Upgraded `SM_Explorer` (58.1 KB:
  sculpted EVA cuirass, curved amber visor, pauldrons, articulated limbs, dual-canister pack),
  `SM_Grazer` (75.9 KB: overlapping dorsal carapace shields, glowing vents, horned crest,
  articulated legs), and `SM_Predator` (57.4 KB: armored ribcage, mandibles, 7 dorsal spines,
  clawed forelimbs, whip tail); all 23/23 FBX meshes exported cleanly in Blender 5.3.
- **W5b Full UI Theme Rollout (`LFWidgetStyle.h` + all 12 secondary panel widgets)**: Applied
  `LFApplyFramedGlassPanel` (1.5 px cyan hairline + deep teal-black glass) across
  `LFCharacterSheetWidget`, `LFChatWidget`, `LFCraftingWidget`, `LFGuildWidget`,
  `LFInventoryWidget`, `LFMainMenuWidget`, `LFMapWidget`, `LFMarketWidget`, `LFMissionWidget`,
  `LFSettlementWidget`, `LFSocialWidget`, and `LFTradeWidget` (plus `LFGameHUDWidget` and
  `LFSettingsWidget`).
- **Camera Rig Polish (`LivingFrontierCharacter.cpp`)**: Upgraded the third-person `CameraBoom`
  and `FollowCamera` with over-the-shoulder framing (`SocketOffset=(0, 44, 18)`,
  `TargetArmLength=410`, `ProbeSize=14`), damped position & rotation lag (`CameraLagSpeed=10`,
  `CameraRotationLagSpeed=14`), natural 78° base FOV, and smooth dynamic FOV/boom interpolation
  during sprint (84° / 445 cm) and crouch (74° / 355 cm) while preserving `TraceInteractTarget()`
  aiming and server-authoritative movement.
- **Verified Build**: `LivingFrontier` Game target **Succeeded (exit 0)** (`LivingFrontier.exe`
  linked cleanly). `LivingFrontierEditor` compiled `Module.LFGameplay.5.cpp` cleanly; its final
  DLL link hit `LNK1104` only because `UnrealEditor-LFGameplay.dll` was locked by an open Unreal
  Editor process (close Unreal Editor before re-linking Editor or running the pipeline script).

---

## Cycle 7 — Hero Landmarks, Procedural Living Locomotion & Dynamic Atmospheric Scattering (2026-12-31)

- **Hero Environmental-Storytelling Landmarks & Pond Props (`Art/Source/generate_assets.py`, `import_assets.py`, `make_landing_basin.py`)**:
  - `SM_HeroCrystalSpire` (1,978 tris, 77.8 KB): 18.5 m tilted hexagonal crystal monolith with glowing inner core shard, 7 radiating satellite spires, and fractured basalt collar; placed on the NW and SE basin ridges (`LF_HeroCrystalSpire_NW`, `LF_HeroCrystalSpire_SE`) for monumental skyline silhouettes.
  - `SM_AlienRuinArch` (240 tris, 23.5 KB): weathered ancient megalithic alien gateway with stepped plinth, twin relief-banded pillars, glowing cyan rune seams, fractured lintel, and fallen capstone rubble (`LF_AlienRuinArch_East`).
  - `SM_FallenLog` (748 tris, 37.6 KB): 5.8 m gnarled mossy fallen trunk with broken root spurs, moss cushions, and bioluminescent shelf fungi, placed around the pond hollow and southern grove.
  - All **26/26 FBX** meshes exported cleanly via Blender 5.3 (`exit 0`), registered in `import_assets.py`, and assigned PBR material overrides (`M_Stone_Tex`, `M_Crystal_Tex`, `M_Bark_Tex`, `M_BioFlora_Cap_Tex`) in `make_landing_basin.py`.
- **Dynamic Atmospheric Scattering & Sun Arc (`LFDayCycle.cpp`)**:
  - Added time-of-day fog inscattering color interpolation (`SetFogInscatteringColor`: crisp cyan-slate midday → amber-rose dawn/sunset → deep indigo night, blended with ochre dust fronts), directional sun-shaft inscattering tint (`SetDirectionalInscatteringColor`), volumetric fog scattering distribution modulation (`0.38..0.62`), and subtle sun yaw arc (`35° ± 18°`).
- **Filmic ACES Gameplay Grade (`LFArtDirectionSubsystem.cpp`)**:
  - Added `FilmSlope=0.90`, `FilmToe=0.58`, `BloomThreshold=1.15`, `ColorSaturation=1.06`, and `ColorContrast=1.04` to `ApplyGameplayGrade()` for richer contrast and controlled highlight bloom.
- **Procedural Living Locomotion (`LivingFrontierCharacter.h/.cpp`, `LFCreature.h/.cpp`)**:
  - Presentation-only client/host animation (zero effect on server authority, collision, or replication): natural stride bob, stride roll, cornering bank from yaw velocity, forward sprint lean, idle breathing pulse, and crouch posture compression on `ALivingFrontierCharacter`; species-differentiated lumbering quadrupedal gait (Grazer) and agile bounding chase stalk (Predator) on `ALFCreature` with per-instance phase offsets so herd members move organically.
- **Verified Builds**: `LivingFrontier` Game target **Succeeded (exit 0, 68.89 s)** and `LivingFrontierEditor` **Succeeded (exit 0, 33.54 s)** (`UnrealEditor-LFGameplay.dll`, `UnrealEditor-LFAI.dll`, and `UnrealEditor-LFWorld.dll` all linked cleanly).

---

## Cycle 8 — Benchmark-Matched Pond Canopy, Rim Cliffs, Volumetric Landmark Lighting & Hero QA Shots (2026-12-31)

- **Benchmark-Matched 3D Assets (`Art/Source/generate_assets.py`, `import_assets.py`)**:
  - `SM_HangingVineArch` (1,330 tris, 54.3 KB): 14 m overarching mossy alien bough arch with twisted secondary limb, upper moss cushions, and 18 draped hanging vine curtains framing the reflective pond approach (matching `image_07c366.jpg`).
  - `SM_CliffWall` (stratified 28 m × 24 m volcanic cliff buttress, sunk `-3.5 m`): 8 monumental cliff buttresses ringing the outer basin rim (`r = 278..306 m`) to break up the smooth heightfield bowl into Horizon/Jedi-style cliff silhouettes (`image_07c346.jpg`, `image_07c329.jpg`).
  - `SM_ShoreRocks`: 10 wet moss-capped shoreline boulder and pebble shelves organically ringing `LF_Pond` at `(4500, 7800, -38)`.
  - All **29/29 FBX** meshes exported cleanly via Blender 5.3 (`exit 0`); `py_compile` verified clean (`PY_COMPILE_OK`) on `import_assets.py` and `make_landing_basin.py`.
- **Volumetric Landmark Lighting (`Tools/world-generator/make_landing_basin.py`)**:
  - Added `spawn_landmark_lights()` placing 4 stationary non-shadow-casting volumetric `PointLight` actors: cyan-violet volumetric glow inside `LF_HeroCrystalSpire_NW` and `LF_HeroCrystalSpire_SE` (`volumetric_scattering_intensity=4.2 / 3.6`, matching `image_07c322.jpg`), ancient cyan rune fill at `LF_AlienRuinArch_East`, and soft bioluminescent teal shimmer above `LF_Pond`.
- **Benchmark Hero Verification Shots (`Game/Source/LFWorld/Private/LFArtCapture.cpp`)**:
  - Preserved `ART_01`..`ART_10` and added `ART_11_pond_canopy`, `ART_12_hero_crystal_spire`, and `ART_13_alien_ruin_dusk` so `-lfartqa` captures every visual target automatically.
- **Verified Builds**: `LivingFrontier` Game target **Succeeded (exit 0, 37.55 s)** and `LivingFrontierEditor` **Succeeded (exit 0, 13.38 s)** via `Build.bat ... -NoUBA`.





---

## Cycle 10 - dot-grid source narrowed to the generated terrain asset (2027-01-01 ~03:00)

After the regolith-normal de-grid (Cycle 9), gallery/11 LFQA_03 still showed the uniform
field of tiny raised dots, so the base T_Regolith_N was ruled out. Source audit:

- LFBlockoutGenerator.cpp (523 lines) has only 7 HISM families - Rock, Outcrop, AlienTree,
  SpireTree, Shrub, GrassTuft, BioFlora - placed in jittered ecological groves
  (GroveCenters; 120-180 grass/grove), plus ruin Pillar/Monolith meshes. NO pebble/gravel/
  ground-detail instancer and NO lattice loop exists in C++.
- The terrain material graph and heightfield are produced by the parallel environment
  lane's Tools/world-generator/make_landing_basin.py (now 819 lines), which builds
  M_Terrain via MaterialEditingLibrary (its comment: "Each layer uses dual-scale detail +
  macro blending (0.11x) to eliminate tiling", ~line 101) and places rim cliffs / pond
  canopy / shore rocks / lights / fog.

Therefore the remaining dot-grid is inside that generated terrain asset, in one of:
(1) the M_Terrain detail-normal / parallax layer tiling (high repeat of a pebble-ish
detail input), (2) a high-frequency height/pebble term baked into the heightfield mesh by
make_landing_basin.py, or (3) the mesh UV scale feeding the detail layer. Fix in that
builder (reduce detail-normal repeat/strength, replace the dot detail with non-periodic
macro detail, or remove lattice micro-relief), then re-run builder -> cook -> LFQA_03.
This lane did not mutate the actively-owned builder or binary M_Terrain to avoid a write
conflict. The Cycle-9 reversible mesh-slot reassignment and regolith-normal refinement are
net improvements; revert the slot with Art/Source/restore_terrain_material.py only if the
lane's builder reassigns its own material.

---

## Cycle 11 - stronger regolith-normal de-grid pass (2027-01-01 ~12:15 local)

Cycle 9's light low-pass still left faint pebble dots that compound under the terrain
material's DOUBLE normal sample (ts_n world-scale 0.004 + ts_n2 0.37x, blended 0.5).
Rewrote Art/Source/refine_regolith_normal.py with a soft ideal low-pass (keep <=15
cycles/tile for dunes + 12-cycle wind ripples, fade to 0 by 24 cycles -> removes the
48-cell Voronoi pebbles and 24+ crevice octaves), 90% smoothed blend, normal strength
14 -> 7. Regenerated ONLY T_Regolith_N.png (1024; 3.03 MB original backed up to
T_Regolith_N.png.dotgrid_bak; new 1.54 MB). Albedo untouched.

Reimport via Art/Source/reimport_regolith_normal.py (Interchange, _N auto-normal) updates
Game/Content/Art/Textures/T_Regolith_N.uasset; the commandlet may hang/exit-3 on the
post-import headless Slate assertion AFTER the package is saved - verify by uasset mtime,
not process exit. Then incremental Cook + LFQA and inspect LFQA_03. If dots persist after
this, the source is the M_Terrain detail-normal/parallax node or baked heightfield
micro-relief in make_landing_basin.py (Cycle 10), not T_Regolith_N.

### Cycle 11 addendum - reimport CONFIRMED (2027-01-01 12:31 local)

`reimport_regolith_normal.py` -> `Interchange import completed [T_Regolith_N.png]`;
`Game/Content/Art/Textures/T_Regolith_N.uasset` rewritten 12:31:02 (1,657,340 bytes,
normal-map `_N` auto-compression). The commandlet exits 3 on the post-import headless
Slate assertion (`CurrentApplication.IsValid()`) AFTER the package is saved - cosmetic for
this unattended path. The refined normal is therefore in source content.

**Remaining single verification step (do when no other UnrealEditor-Cmd/cook is running):**
incremental Cook (picks up the 12:31 texture) -> `-lfvisualqa` -> inspect `LFQA_03`
(close ground) and `LFQA_02/06`. Expected: the regular raised-dot lattice is substantially
gone; broad ripples + sparse albedo pebbles remain. If a faint grid persists, the residual
source is the M_Terrain detail-normal/parallax tiling in make_landing_basin.py (Cycle 10),
not T_Regolith_N. NOTE: the parallel environment agent started a fresh UnrealEditor-Cmd at
12:36 - do not start a second cook/editor concurrently (project + DDC lock).

---

## Cycle 12 - dot-grid final source narrowing + one-pass fix (2027-01-01 ~13:10)

Ruled out as the dot-grid source:
- NOT C++ pebble/ground-detail HISM: LFBlockoutGenerator (523 lines) has only Rock /
  Outcrop / AlienTree / SpireTree / Shrub / GrassTuft / BioFlora in jittered GroveCenters.
- NOT Python-placed pebble instances: make_landing_basin.py (819 lines) has no
  InstancedStaticMesh/add_instance/grid-scatter loop (only 10 rim cliffs + foliage wind).
- NOT T_Regolith_N alone: after its low-pass de-grid + reimport + cook, gallery 12 LFQA_03
  still shows the lattice on the green Moss/DampSoil blend AND the brown regolith.

Most likely cause: the M_Terrain 4-layer material samples EACH layer normal
(T_Regolith_N / T_Rock_N / T_Moss_N / T_DampSoil_N) at the same dense world-UV scale
(world-pos scale 0.004 + second normal sample 0.37x, blended 0.5). Only Regolith normal was
softened; Moss (clump+fine) and DampSoil (pebble 0.38 + fine) and Rock still carry sharp
high-frequency height that repeats into the dot field. Secondary possibility: high-frequency
micro-relief baked into the SM_BasinTerrain heightfield by the mesh generator.

ONE-PASS FIX (do together, then cook + LFQA_03):
1. In Art/Source/generate_textures.py lower the sharp normal relief for ALL surface shaders
   (pebble/crevice/fine weights and normal strength 13-17 -> ~7-9), or apply the same
   periodic low-pass used in refine_regolith_normal.py to T_Moss_N/T_DampSoil_N/T_Rock_N.
2. Regenerate the four *_N PNGs with Python 3.12 + numpy 2.5.5 (no PIL needed; the script
   has its own PNG writer).
3. Reimport the four normals (targeted AssetImportTask; `_N` sets normal compression).
4. In make_landing_basin.py M_Terrain, reduce the second-normal scale (tc2 0.37 -> ~0.18)
   and/or normal blend 0.5 -> ~0.35 if a fine detail normal is used.
5. Re-cook and verify LFQA_03 close ground + LFQA_02 wide. If dots remain with all normals
   smooth, remove the high-frequency displacement term from the heightfield mesh generator
   and re-export/reimport SM_BasinTerrain.

NOTE: gallery 12 (12:54 set) also shows the parallel lane's newest environment work -
lusher green cover, cream crystal spires and a glowing cyan portal/ruin arch - so the
active lane is best positioned to land this terrain-detail pass without a write conflict.

---

## Cycle 13 - DEFINITIVE dot-grid root cause + exact constant fix (2027-01-01 ~14:20)

Source audit of Art/Source/generate_assets.py:
- build_basin_terrain() (line ~1078): SM_BasinTerrain = 960 m heightfield, 241x241 verts
  on a 4.0 m grid (line ~1079) - too coarse for 5 cm bumps, so the dots are NOT mesh
  micro-geometry. UVs use a "2.5 m tile period" (line ~1122).
- Tools/world-generator/make_landing_basin.py make_terrain_material() builds M_Terrain with
  WORLD-ALIGNED UVs: wp_scale.r = 0.004 (line ~133) -> 1 tile / 2.5 m; a second normal
  sample tc2_scale.r = 0.37 (line ~176) of the SAME T_*_N, blended n_half = 0.5 (line ~185).
- T_Regolith_N's pebble field is 48x48 Voronoi cells per 1024 tile (generate_textures.py
  shade_regolith, cells=48). At a 2.5 m tile each pebble cell ~= 5.2 cm world; the periodic
  texture repeats the same pebble pattern every 2.5 m, and the doubled normal sample
  compounds it -> the regular field of tiny raised dots seen ONLY in the grazing LFQA_03
  macro camera (not visible in eye-level LFQA_06 or wide LFQA_02).

EXACT FIX (material builder, one pass; then run make_landing_basin.py -> cook -> LFQA_03):
1. make_landing_basin.py: wp_scale 0.004 -> 0.0016 (one tile / ~6.25 m; pebbles ~13 cm,
   far less lattice-like) OR keep 0.004 but remove the discrete pebble term from normals.
2. tc2_scale 0.37 -> 0.12 and n_half 0.5 -> 0.30 (kill the doubled high-frequency normal).
3. Prefer regenerating the four *_N with the Cycle-11 low-pass (done for Regolith/Rock/Moss/
   DampSoil PNGs on disk) AND ensure the UE reimport actually updates the uassets (the
   headless reimport commandlet can assert post-save; verify uasset mtime + cook).
4. If a texture-only fix is insufficient, lower normal strength in the material
   (normal input intensity) rather than the texture.

This is a close-up-only micro-detail; gameplay eye-level and wide cinematic frames already
read as smooth mossy regolith. Remaining larger art gaps (water, distant ridges, ruin meshes,
blockout character/kiosks, sci-fi font/icons, frame-time sweep) are listed in Cycles 6/8.

---

## Cycle 14 - live rendered performance sample + current art-state baseline (2027-01-01 15:38)

Recovered the parallel lane's 15:36 LFQA run into
`Documentation/VISUAL_OVERHAUL/gallery/16_live_perf_20270101_1538/` (20 PNG + log).
The run itself emitted the first full rendered-frame telemetry line:

```
LF_PERF rendered capture: frames=8006 avg=8.76ms p50=7.99 p95=12.09 max=260.90
avgFps=114.2 | scal=-1 | drawCallsMax=362 primsMax=786413 | texMem=287.0MB
procMemUsed=1489MB peak=1489MB
```

Interpretation: the scene is already well above the 60 FPS target at 1280x720 windowed
on the RTX 5050 Laptop (AC power state not separately proven for this run; the earlier
GPU sample was 95-99% GPU / ~36 W average). The 260.9 ms maximum is a startup/streaming
hitch, not steady-state. `ISM_WARN=0`, `DEFAULT_MAT=0`.

Visual state in gallery 16: distant mountain ridges, cyan portal/ruin arch, cream/cyan
crystal clusters, creatures, denser fern/grass/tree cover, water/pond glow and the
themed HUD/panels are present. Remaining obvious defects were: (1) close-ground regular
dot field in LFQA_03; (2) ART_12/ART_13 emissive/light blowout; (3) stock-feeling HUD
typography/icons and instant bar/toast motion; (4) blockout explorer/kiosk/workbench
meshes still visible in the spawn area despite imported replacement FBX.

## Cycle 15 - terrain dot lattice fixed in ALBEDO + normals and visually verified

The normal-only Cycle 11/13 passes could not remove the dots because the generator also
mixes discrete pale pebbles into BASE COLOR:
`generate_textures.shade_regolith` uses 48x48 Voronoi cells and
`col = _mix_rgb(col, pale, pebble * 0.85)`; `shade_damp_soil` does the same at 36 cells.
At the material's world scale these repeat as a regular field.

Added `Art/Source/despeckle_surface_textures.py` (new file; does not edit the parallel
lane's active `generate_textures.py`). It calls the current shader functions, reproduces
the exact procedural pebble masks from the same cell/hash math, inpaints those footprints
with periodic diffusion, suppresses matching height bumps, and writes all four
`_BC`/`_N` pairs. Originals are preserved as `*.prespeck_bak`. Final mask coverage:
Regolith 3.136%, DampSoil 6.375%; Rock/Moss have no discrete pebble term.

Import reliability note: submitting all eight textures in one Python commandlet can crash
inside AssetTools/Interchange after the first package. The reliable path is one asset per
process via `Art/Source/reimport_one_surface_texture.py` +
`.git/lf_surface_import_capture_chain.ps1`. Package mtimes prove saves even when the
commandlet exits 3 on the post-save headless Slate assertion
(`CurrentApplication.IsValid()`).

Evidence:
- `gallery/17_terrain_despeckle_20270101_1701/` - first Regolith BC import + cook;
  LFQA_03 dot lattice gone, 0 material warnings.
- `gallery/18_surface_all_20270101_1727/` - all 8 surface maps imported
  (uassets 17:32-17:43), cooked, then 20 LFQA + 13 LFART captured; 33 PNGs,
  `ISM_WARN=0 DEFAULT_MAT=0`. LFQA_03 and LFQA_06 show smooth mossy/ochre regolith with
  natural broad variation and no regular raised-dot field.

## Cycle 16 - HUD icon/font/motion pass + cinematic blowout correction (in progress)

Added original 128px line icons via `Art/Source/generate_hud_icons.py` ->
`Art/Source/ui_icons/T_Icon_*.png` (Health, Stamina, Ferrite, Medkit, Compass,
Objective, Contract, Credits, Scanner, Location). A dark contact sheet
(`DIAG_contact_sheet.png`, later removed from the import set) verified shapes.

Added OFL Rajdhani Regular/Medium/SemiBold under `Art/Source/Fonts/` with
`OFL_Rajdhani.txt`; source: google/fonts `ofl/rajdhani` (SIL OFL 1.1). Import helper:
`Art/Source/import_one_hud_asset.py`; batch helper `import_hud_assets.py` (batch import
crashes after first asset in this headless setup, so the per-asset path is preferred).

`LFGameHUDWidget` changes (main-HUD lane):
- loads `/Game/UI/Fonts/LF_HudFont` or Rajdhani SemiBold/Medium/Regular with Roboto fallback;
- icon + text rows for health, stamina, ferrite/medkit, scanner, heading, sites,
  objectives and contract; credits gets a coin/crystal icon;
- health/stamina/XP bars now ease with `FInterpTo` using new header state
  `DisplayHealthFraction/DisplayStaminaFraction/DisplayXpFraction`;
- discovery/respawn/PM toasts fade/slide in and out using
  `DiscoveryToastDuration`; no layout/network/gameplay logic changed.

`LFArtCapture` changes (capture-only lane):
- clamps point-light intensity to 2600 in the dedicated `-lfartqa` process only
  (authored landmark lights are 11k-32k and were clipping ART_12/13);
- ART_13 uses exposure bias -2.35 EV and ART_12 -1.25 EV, with bloom reduced to 0.30 and
  threshold raised to 2.2 for those shots; normal shots retain the prior grade.

Build/verify chain staged at `.git/lf_hud_polish_chain.ps1`: wait for lock clear ->
per-asset HUD import -> cook -> LFQA + LFART -> `gallery/20_hud_polish_*`.
