# 2026-12-27 — Packaging the current Windows client (fresh candidate)

## What was packaged

- Source: working tree at `8da5856` (KI-024 collision fix + follow-ons) plus the other agent's
  then-uncommitted in-tree edits (sprint probe). Binary staged: `Game/Binaries/Win64/LivingFrontier.exe`
  built 22:13:32 (Editor + Game targets built green before the packaging run).
- Tool: RunUAT `BuildCookRun` with no `-build` step (stage the already-built binary):
  ```
  RunUAT.bat BuildCookRun -project=<repo>\Game\LivingFrontier.uproject -noP4 -platform=Win64
      -clientconfig=Development -cook -stage -pak -archive
      -archivedirectory=<repo>\Dist\Windows -map=/Game/Maps/LandingBasin
      -nocompileeditor -unattended -utf8output
  ```
  Exit 0, `BUILD SUCCESSFUL` (log `uat_rc1.log`, `uat_package.log`).
  This is now wrapped by `Tools/build-tools/package_windows.ps1` (tested: re-ran it end to end,
  exit 0, package refreshed 22:32).
- Output: **830 MB** in `Dist\Windows` — `LivingFrontier.exe`, `LivingFrontier.pdb`,
  `LivingFrontier\Content\Paks\LivingFrontier-Windows.pak` (10.2 MB) + `.ucas` (125.6 MB) +
  `.utoc`, `Engine\` runtime, manifests.
  The previous package (built 2026-12-26, before the KI-024 collision fix) was moved to
  `Dist\Windows_2026-12-26_prev` (not deleted).

## Verification of the packaged build

1. **Headless launch / self-check** (packaged exe, from `Dist\Windows`):
   ```
   LivingFrontier.exe /Game/Maps/LandingBasin -nullrhi -unattended -nosplash -nosound -nop4 -lfautotest
   ```
   Log (picked up from `Saved\Logs\LivingFrontier_2.log`):
   ```
   LF spawn: 'LFPlayerController_...' -> 'PlayerStart_0' at V(Z=250.00)
   LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)
   LF pawn spawn: 'LivingFrontierCharacter_...' at V(Z=250.00) (authority=1, local=1)
   LFAutoTest SERVER: authority self-check complete - 7 passed, 0 failed.
   LF World: restored 4 structure(s) from the world document (seq 1264).
   ```
   No `Error:` / `Fatal` lines in the run. (The `LogWindows: File 'aqProf.dll' does not exist`
   lines are benign optional profiler DLLs.)

2. **Real-renderer capture run** (packaged exe, GPU windowed, self-exits after 5 shots):
   ```
   LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -unattended -nosplash
   ```
   Log `Saved\Logs\LivingFrontier_2-backup-...16.55.04.log`:
   `LFVisualCapture: 5 vantage points queued (dwell 2.5s)` -> 5 x `captured 'LFQA_0N_...'` ->
   `done - 5 shot(s) requested` -> `RequestExit(0)` -> exit code 0. No errors.
   Screenshots (5 fresh PNGs, 1066x666, 22:24:48–22:25:03):
   `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows\LFQA_0[1-5]_*.png`.

   Pixel statistics (Pillow; the reviewing model cannot view images, so these only prove the
   frames are non-degenerate, not that they look good):

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | 01_spawn_ground | 93.2 | 79.0 | 39.3 | 180 |
   | 02_basin_wide | 116.2 | 70.9 | 25.2 | 142 |
   | 03_ferrite_close | 135.9 | 55.1 | 12.2 | 109 |
   | 04_scenery_line | 94.9 | 78.3 | 37.9 | 162 |
   | 05_from_range | 100.2 | 74.4 | 33.6 | 117 |

   These are in the same range as the 2026-12-26 packaged capture (meanLuma 99–145, distinct
   colours 89–137), i.e. no visual regression detectable from statistics.

## Honest limits

- No human/input-driven playthrough was performed; no image-quality judgement (model has no
  image input) — compositions/silhouettes are unjudged.
- Development configuration, not Shipping. No installer, no code signing, no clean-machine test.
- Dedicated server target still blocked (KI-007, launcher engine lacks Win64 Server) — this is
  the listen-server client package.
- The staged binary is a working-tree build (includes the other agent's then-uncommitted sprint
  probe edits); rebuild after committing if a source-pinned package is needed.
- The `-lfvisualqa` capture ran with a second older headless process still alive in the same
  package directory for a while (the log rotated to `_2`, the capture log is the backup file);
  the capture itself exited 0 and wrote all 5 shots. Leftover processes were killed.
