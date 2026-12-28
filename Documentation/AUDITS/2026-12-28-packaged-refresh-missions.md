# 2026-12-28 - Packaged candidate refreshed with missions, mission panel, Salvage Rush and HUD milestones (T-069)

## Package

- Repackaged `Dist\Windows` from the current tree: HEAD `06c5057` (plus the already-committed
  `21b0b49` Salvage Rush, `b9ba854` mission panel, `3463aec` mission chain, `f184207` HUD
  milestones). Editor and Game targets reported `Target is up to date` / `Result: Succeeded`
  (game exe timestamp 15:21:25).
- The previous package (14:15 exe) was moved to `Dist\Windows_2026-12-28_1415_prev` (earlier
  `Windows_2026-12-28_pre_package_prev` and `Windows_2026-12-26_prev` kept).
- `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0. New archive: exe
  15:21:25, `LivingFrontier-Windows.pak` 15:37:29, ~832 MB staged Development build.

## Verification on the refreshed package (exe 15:21:25, paks 15:37)

1. **Account E2E** `Dist\Windows\LivingFrontier.exe "LandingBasin" -lfaccounttest=<email>:<pass>
   -nullrhi -unattended -nosound -windowed -log -abslog=...` (`.git/pkg84_account.log`):
   fresh account `pkg84-2906e4012d@livingfrontier.local` (user `d698593c-313a-4f90-8d7f-38accef9e896`):
   - `LF Account: signed in ...`; `PASS sign-in`
   - `PASS character list`; created `Pathfinder` (`char_36ad0ff2da4a`)
   - `session received on the game server ... char_36ad0ff2da4a`
   - `Persistence: using the signed-in account session for char_36ad0ff2da4a ...`
   - `Persistence ready for char_36ad0ff2da4a (loaded seq 1)`
   - `PASS account save landed - stored seq 2`
   - `LF AccountTest: RESULT PASS (character char_36ad0ff2da4a).`
   No ensures. (Guest `char_Pilot-C8187C0C` loaded as a new character.)
2. **Headless self-check** (`-lfautotest -nullrhi`, `.git/pkg84_headless.log`):
   - `LF position guard self-check: PASS`; `authority self-check complete - 8 passed, 0 failed`
   - `LF World: restored 4 structure(s) and 10 settlement(s) from the world document (seq 1518)`
   - **Missions ran in the package:** `LF Mission: 'First Light' (mission_first_light) ... -> +25 credits, +40 XP.`
     and `LF Mission: 'Foothold' (mission_foothold) ... -> +40 credits, +60 XP.`
   - `build check A pass`, `build check B pass`, `build self-check using site V(X=6127.12, Y=1909.55, Z=298.15) for owner 'char_Pilot-C8187C0C'`,
     `build check C pass - structure 'struct_6127_1910_448' built at ...` (the T-063 legal-site search),
     `authority self-check complete - 9 passed, 0 failed`
   - `build check D pass - building issued a world save (seq 1519 -> 1520)`,
     `build self-check complete - 4 passed, 0 failed`, `demolish self-check complete - 3 passed, 0 failed`.
   The packaged `-lfautotest` process does not self-exit; it was stopped via its command line after
   the build self-check completed.
3. **Real-renderer visual capture** (`-lfvisualqa -windowed -unattended -nosplash`,
   `.git/pkg84_visualqa.log`): 5 vantage points, 5 fresh PNGs 640x480 (15:41:52-15:42:06),
   `LFVisualCapture: done - 5 shot(s) requested`, `FPlatformMisc::RequestExit(0, ...)`.

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | LFQA_01_spawn_ground | 78.0 | 80.0 | 49.5 | 173 |
   | LFQA_02_basin_wide | 96.9 | 77.9 | 37.7 | 136 |
   | LFQA_03_ferrite_close | 113.2 | 71.4 | 26.9 | 105 |
   | LFQA_04_scenery_line | 79.5 | 79.8 | 48.2 | 141 |
   | LFQA_05_from_range | 83.6 | 77.5 | 44.7 | 106 |

   (Pillow statistics via `.git/imgstats2.py`; the images themselves were not viewed - the model
   has no image input.)

## Notes / limits

- The packaged candidate is a Development build, tested on this machine against the local Docker
  Nakama/Postgres stack; no clean-machine installer test was performed.
- The test world now holds 4 structures and 11 settlements (seq 1521) after these runs - each
  headless run adds its probe structure legitimately via the T-063 site search.
- Packaged screenshots are 640x480 (default window when `-ResX/-ResY` are not passed for
  `-lfvisualqa`); the previous audit's 1066x666 images were from a larger window. Only pixel
  statistics were checked.
- The mission chain, panel and events are covered by the dev 2-client harness (25/25 gates as of
  `b9ba854`); this round's package itself was exercised headless + account + visual capture only.
