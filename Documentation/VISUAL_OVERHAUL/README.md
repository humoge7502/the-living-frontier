# The Living Frontier — Visual Transformation Workspace

Executive art-direction / rendering / QA lane for the mission: turn the low-poly
prototype basin into a believable premium sci-fi alien frontier **without breaking the
verified gameplay, multiplayer, persistence or the 29-gate QA harness**.

This folder is the durable record. Every visual claim here is backed by a real frame
captured from the actual running game — no mockups, no external art passed off as in-game.

## Start here

1. **[`00_VISUAL_AUDIT_2026-12-31.md`](./00_VISUAL_AUDIT_2026-12-31.md)** — evidence-based
   audit of the real pipeline, root-cause map (R1–R9), architecture reality (code-generated
   heightfield + C++ scatter, **not** Landscape/WP), machine/perf context and the prioritized
   W1–W6 plan.
2. **[`01_ART_DIRECTION.md`](./01_ART_DIRECTION.md)** — the original visual identity
   ("lived-in survey frontier on a living mineral-rich world"), palette tokens, terrain
   layer stack, ecology/biomes, crystal language, lighting/weather/water, HUD tokens,
   camera and performance targets. Translates the four reference images without copying them.
3. **[`02_RUNBOOK_AND_LOG.md`](./02_RUNBOOK_AND_LOG.md)** — exact build / LFQA / LFART /
   perf commands, the parallel-lane coordination + build-lock rules, and the dated
   Cycle 0–3 log with what changed, what was verified, and the precise remaining punch-list.
4. **[`ASSET_PROVENANCE.md`](./ASSET_PROVENANCE.md)** — asset register + licensing intake
   rules. All current art is original procedural (repo scripts) or Epic engine content;
   no third-party pack is imported yet.

## Evidence gallery (real captures)

| Folder | Frames | What it proves |
|---|---|---|
| `gallery/00_baseline_20261231_1540/` | 20 LFQA | Original prototype look (preserved before changes) |
| `gallery/00b_pre_artlane_20261231_1649/` | 20 LFQA | Parallel lane's sky/foliage pass, pre-this-lane-code |
| `gallery/00c_gameplay_grade_20261231_1659/` | 20 LFQA | First run with the gameplay post grade (log included) |
| `gallery/01_lfart_cycle1_20261231_1709/` | 10 LFART | First cinematic/time-of-day set + run log |
| `gallery/02_lfart_cycle1c_20261231_1732/` | 10 LFART | Runtime crystal targeting, corrected phases, darker night |
| `gallery/03_hud_restyle_20261231_1909/` | 20 LFQA | Restyled main HUD + all panels still rendering (exit 0) |
| `gallery/04_integrated_20261231_1941/` | 10 LFART | Integrated tree: parallel lane ferns/saplings/star-dome + this lane grade |

`gallery/perf/` holds GPU sampler CSVs (only valid when sampled **during** a rendered run).

## Code delivered by this lane (compile-green, runtime-verified)

- `Game/Source/LFWorld/Public/LFArtDirectionSubsystem.h` + `Private/LFArtDirectionSubsystem.cpp`
  — auto-discovered World Subsystem: restrained gameplay post grade; no-op in editor /
  commandlet / `-nullrhi`; spawns the capture director only on `-lfartqa`.
- `Game/Source/LFWorld/Public/LFArtCapture.h` + `Private/LFArtCapture.cpp`
  — `-lfartqa` → 10 deterministic `LFART_*.png` shots (same poses as LFQA + golden/sunset/
  night), runtime-targeted crystal close-ups, cinematic grade, per-shot time-of-day.
- `Game/Config/DefaultEngine.ini` — explicit Lumen GI/reflections, Virtual Shadow Maps,
  volumetric fog/cloud/sky, AO/bloom quality baseline.
- `Game/Source/LFGameplay/Private/LFGameHUDWidget.cpp` — `LFUI` theme tokens + hairline
  glass panels, themed bars/text (layout and logic unchanged).
- `tools/sample_gpu.ps1` — read-only GPU/VRAM/power/clock + process-memory sampler.

## Reproduce

```powershell
# Build (mutex-aware; refuses while the game/editor/compiler is running)
powershell -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1 -Target Game

# Cinematic art gallery (10 LFART frames -> Game/Saved/.../Screenshots/Windows)
Game\Binaries\Win64\LivingFrontier.exe /Game/Maps/LandingBasin -lfartqa -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nop4 -d3d12

# Full UI regression (20 LFQA frames)
Game\Binaries\Win64\LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -ResX=1280 -ResY=720 -unattended -nosplash -nop4 -d3d12
```
Frames land under `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/`
in this setup — copy them into a new numbered `gallery/NN_*` folder immediately (the next
run overwrites the shared `LFQA_*` / `LFART_*` names).

## Current honest status

The rendering/atmosphere/capture/HUD-theme/measurement **foundation is done and proven
with real frames**. The world still reads as a stylized low-poly prototype in close-up:
the top defects are the **terrain seam + tiling**, the **floating crystal rock-puck and
chevron normal banding**, **floating WIP foliage cards**, **card-alpha ferns / repeated
trees**, blockout structures/character, and missing water/distant ranges. These are the
active files of the parallel art lane (`make_landing_basin.py`, `generate_assets.py`,
`generate_textures.py`, `import_assets.py`, `LFBlockoutGenerator.*`, `LFWindDust.*`,
`/Game/Materials`, `/Game/Maps/LandingBasin`). The exact fixes and order are in
[`02_RUNBOOK_AND_LOG.md` → "Next highest-value actions"](./02_RUNBOOK_AND_LOG.md).

**Rule for the next agent:** keep the build green, never claim a visual/perf result
without a real captured frame or measurement, preserve gameplay/authority gates, and
coordinate file ownership with the parallel lane instead of editing the same generator
or map files concurrently.
