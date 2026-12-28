# 2026-12-28 - Packaged candidate refreshed with chat archive, world-event chat announcements and deterministic event schedule (T-080)

## Package

- Repackaged `Dist\Windows` from the current tree (HEAD `d01bee3`): Editor and Game targets both
  rebuilt `Result: Succeeded`; game exe **17:54:45**.
- `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**, exit 0. New
  `LivingFrontier-Windows.pak` 17:56:47. Previous package (17:02) kept as
  `Dist\Windows_2026-12-28_1702_prev`; the older backups remain
  (`Windows_2026-12-28_1537_prev`, `Windows_2026-12-28_1415_prev`,
  `Windows_2026-12-28_pre_package_prev`, `Windows_2026-12-26_prev`).

## Verification on the refreshed package

1. **Account E2E** (`-lfaccounttest`, `.git/pkg90_account.log`): fresh account
   `pkg90-cefb9deeb2@livingfrontier.local` (user `37c941b3-e945-470c-8fae-1750b503ce27`):
   `PASS sign-in`, `LF Chat: restored 8 archived line(s) from the chat archive (seq 13).`,
   `PASS character list`, created `Pathfinder` (`char_87e3d66762ea`), `Persistence: using the
   signed-in account session ...`, `Persistence ready ... (loaded seq 1)`,
   `PASS account save landed - stored seq 2`, **`LF AccountTest: RESULT PASS`**. No ensures.
   The packaged relay restored the chat archive on start (chat archive T-077 is in the package).
2. **Headless self-check** (`-lfautotest -nullrhi`, `.git/pkg90_headless.log`):
   - `LF position guard self-check: PASS`
   - `LF Chat: restored 8 archived line(s) from the chat archive (seq 13).`
   - `authority self-check complete - 9 passed, 0 failed` (initial pass)
   - `LF WorldEvent: stored schedule ignored because a -lfevent* test override is active.`
     (the T-079 `-lfautotest` deterministic schedule rule), followed by
     `LF World: restored 1 structure(s) and 4 settlement(s) from the world document (seq 1571).`
   - missions: `LF Mission: 'First Light' ... +25 credits, +40 XP` and `Foothold` `+40 credits, +60 XP`
   - build checks A/B/C pass: `build self-check using site V(X=6127.14, Y=1909.56, Z=298.15) for
     owner 'char_Pilot-939AEFB4'` -> `struct_6127_1910_448`; `authority self-check complete -
     10 passed, 0 failed`; build check D world save seq 1572 -> 1573;
     `build self-check complete - 4 passed, 0 failed`; `demolish self-check complete - 3 passed,
     0 failed`.
   - at 45 s into the run: `LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.` and
     `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` (T-076 announcement;
     deterministic default schedule under `-lfautotest`, T-079).
   The packaged `-lfautotest` process does not self-exit; it was stopped by command line after
   the `[SYSTEM]` announcement was observed.
3. **Real-renderer visual capture** (`-lfvisualqa -windowed -unattended -nosplash`,
   `.git/pkg90_visualqa.log`): 5 fresh PNGs 640x480 written 18:04:34-18:04:48,
   `LFVisualCapture: done - 5 shot(s) requested`, `FPlatformMisc::RequestExit(0, ...)`.

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | LFQA_01_spawn_ground | 77.9 | 80.0 | 49.5 | 174 |
   | LFQA_02_basin_wide | 96.8 | 77.9 | 37.7 | 144 |
   | LFQA_03_ferrite_close | 113.2 | 71.3 | 26.9 | 104 |
   | LFQA_04_scenery_line | 79.4 | 79.8 | 48.2 | 145 |
   | LFQA_05_from_range | 83.5 | 77.4 | 44.7 | 107 |

   (Pillow statistics via `.git/imgstats2.py`; the images themselves were not viewed - the model
   has no image input.)

## What is new in this package vs the 17:02 one

- T-076 world events announce start/end/underway in the replicated chat transcript as `SYSTEM`
  (`FRONTIER`-style server speaker; log shows `LF Chat: [SYSTEM] ...`).
- T-077 persistent chat archive: relay restores the newest archived lines on start and mirrors
  accepted lines via `lf_chat_append`; packaged logs show `restored 8 archived line(s) ... (seq 13)`.
- T-079 `-lfautotest` uses the default 45 s event schedule (ignores the persisted event snapshot);
  the 45 s Aether Bloom announcement is visible in the packaged run.
- T-074/T-072 economy revision guard + authority check 11 (the package's headless run reports
  authority 10/0 - the checks in this binary include the new out-of-range build check).
- T-078 documentation set (repo docs only, not in the package).

## Limits

- Development build verified on this machine against the local Docker stack; no clean-machine or
  installer test.
- Screenshots 640x480 (default window for `-lfvisualqa`); only pixel statistics and capture log
  checked, not the images.
- With T-079, `-lfautotest` runs no longer exercise the persisted event restore; the packaged
  headless run deliberately shows `stored schedule ignored` and the default 45 s Aether Bloom.
  T-073's restore path was verified earlier on the dev binary.
- The 2-client harness 26/26 gates run (round 89) was on the dev binary (exe 17:39:25), not on the
  packaged exe; the packaged exe was verified headless + account + visual capture.
- After these runs the test world document is at seq 1573+ with 1-2 structures and 4 settlements
  (test artifacts).
