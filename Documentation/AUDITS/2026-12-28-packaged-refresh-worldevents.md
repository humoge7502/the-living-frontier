# 2026-12-28 - Packaged candidate refreshed with world-event persistence and verified (T-075)

## Package

- Repackaged `Dist\Windows` from the current tree: game exe built **16:59:50** (Editor + Game
  targets `Result: Succeeded` after T-073 world-event persistence and T-072 authority check 11).
- `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**, exit 0 (it printed a warning
  that three `LivingFrontier` processes from the concurrent agent's harness were running; the
  default no-build cook/stage is unaffected). New `LivingFrontier-Windows.pak` 17:02:39.
- Previous package moved to `Dist\Windows_2026-12-28_1537_prev`; the older backups
  (`Windows_2026-12-28_1415_prev`, `Windows_2026-12-28_pre_package_prev`, `Windows_2026-12-26_prev`)
  are kept.

## Verification on the refreshed package

1. **Account E2E** (`-lfaccounttest`, `.git/pkg87_account.log`):
   fresh account `pkg87-a7fc001409@livingfrontier.local` (user `1bd9896d-b11a-420a-99e2-da9f170338a0`):
   `PASS sign-in`, `PASS character list`, created `Pathfinder` (`char_a4c050ff45c7`), session
   received on the game server, `Persistence: using the signed-in account session ...`,
   `Persistence ready ... (loaded seq 1)`, `PASS account save landed - stored seq 2`,
   **`LF AccountTest: RESULT PASS`**. No ensures.
2. **Headless self-check** (`-lfautotest -nullrhi`, `.git/pkg87_headless.log`):
   - `LF position guard self-check: PASS`
   - `authority self-check complete - 9 passed, 0 failed` (initial pass)
   - **world event restored from the persisted document:**
     `LF WorldEvent: restored schedule - next event in 148s (Salvage Rush).`
   - `LF World: restored 1 structure(s) and 3 settlement(s) from the world document (seq 1548).`
   - **missions ran in the package:** `LF Mission: 'First Light' ... +25 credits, +40 XP` and
     `LF Mission: 'Foothold' ... +40 credits, +60 XP`
   - build check A/B/C pass: `build self-check using site V(X=3054.80, Y=2139.00, Z=298.15) for
     owner 'char_Pilot-5CE190A1'` -> `struct_3055_2139_448` built; `authority self-check complete
     - 10 passed, 0 failed`
   - build check D pass: world save seq 1549 -> 1550; `build self-check complete - 4 passed, 0
     failed`; `demolish self-check complete - 3 passed, 0 failed`.
   As before, the packaged `-lfautotest` process does not self-exit; it was stopped by command
   line after the build self-check completed.
3. **Real-renderer visual capture** (`-lfvisualqa -windowed -unattended -nosplash`,
   `.git/pkg87_visualqa.log`): 5 fresh PNGs 640x480 written 17:06:55-17:07:09,
   `LFVisualCapture: done - 5 shot(s) requested`, `FPlatformMisc::RequestExit(0, ...)`.

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | LFQA_01_spawn_ground | 77.9 | 80.0 | 49.5 | 171 |
   | LFQA_02_basin_wide | 96.8 | 77.9 | 37.7 | 139 |
   | LFQA_03_ferrite_close | 113.2 | 71.3 | 26.9 | 104 |
   | LFQA_04_scenery_line | 79.4 | 79.8 | 48.2 | 147 |
   | LFQA_05_from_range | 83.5 | 77.4 | 44.7 | 112 |

   (Pillow stats via `.git/imgstats2.py`; the images were not viewed - no image input.)

## What is in this package beyond the previous one (15:37)

- T-070 survey map: replicated structure (S) and other player (P) markers + counts.
- T-072 authority check 11: out-of-range build refused before any cost.
- T-073 persisted world-event schedule (`worldEvent` in the world document, restored on load) -
  visible in this run's `restored schedule ... (Salvage Rush)` line.
- T-074 economy revision guard (stale saves after trade/transfer refused).
- The earlier T-066/T-068 mission chain + panel are present (First Light / Foothold logged above).

## Limits

- Development build verified on this machine against the local Docker stack; no clean-machine or
  installer test.
- Screenshots 640x480 (default window for `-lfvisualqa`); only pixel statistics and the capture
  log were checked, not the images themselves.
- This package was verified headless + account + visual capture; the 2-client harness (25/25 gates
  at 5f83442) and the world-event persistence in-game checks (T-073) ran on the dev binary, not on
  the packaged exe. The packaged headless log does show the persisted event schedule restored.
- Test world document state after these runs: seq 1550, 1 structure, 3 settlements (test artifacts).
