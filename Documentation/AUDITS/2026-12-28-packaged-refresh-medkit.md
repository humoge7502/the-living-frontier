# 2026-12-28 - Packaged candidate refreshed with Field Medkit, Medkit HUD and latest docs (T-086)

## Package

- Repackaged `Dist\Windows` from the current tree (HEAD `b2f0ca6` + `613b410` docs): Editor and
  Game targets built/current (`Result: Succeeded`); game exe **18:19:59** (from the concurrent
  agent's Game build after the medkit work - UBT reported up to date); Editor target rebuilt
  2026-12-28 (242 s).
- `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**, exit 0 (cook took several
  minutes because the editor build had changed assets/code). New
  `LivingFrontier-Windows.pak` **19:01:49**. Previous package (17:56) kept as
  `Dist\Windows_2026-12-28_1756_prev`; older backups remain
  (`Windows_2026-12-28_1702_prev`, `_1537_prev`, `_1415_prev`, `_pre_package_prev`, `_2026-12-26_prev`).

## Verification on the refreshed package

1. **Account E2E** (`-lfaccounttest`, `.git/pkg92_account.log`): fresh account
   `pkg92-d63274c257@livingfrontier.local` (user `8c773a81-e2d6-4c16-b76a-eb77f65ea21d`):
   `PASS sign-in`; `LF Chat: restored 8 archived line(s) from the chat archive (seq 31).`;
   `PASS character list`; created `Pathfinder` (`char_39bc88c24b9a`); session received; persistence
   joined the account session; `PASS persistence ready ... (loaded seq 1)`;
   `PASS account save landed - stored seq 2`; **`LF AccountTest: RESULT PASS`**. No ensures.
2. **Headless self-check** (`-lfautotest -nullrhi`, `.git/pkg92_headless.log`):
   - `LF position guard self-check: PASS`; `LF Chat: restored 8 archived line(s) ... (seq 31).`
   - **Field Medkit in the package:** `LF LivingFrontierCharacter_2147482420 used a Field Medkit:
     health 90 -> 120 (medkits left 0).` and `authority check 12 pass - Field Medkit healed
     90 -> 120 and consumed the item (medkits left 0).`; `authority self-check complete - 10
     passed, 0 failed` (first pass).
   - `LF WorldEvent: stored schedule ignored because a -lfevent* test override is active.`;
     `LF World: restored 2 structure(s) and 6 settlement(s) from the world document (seq 1607).`
   - missions: `First Light` (+25 credits, +40 XP), `Foothold` (+40 credits, +60 XP).
   - build checks A/B/C pass: `build self-check using site V(X=1027.13, Y=4854.05, Z=298.15) for
     owner 'char_Pilot-07F81152'` -> `struct_1027_4854_448`; `authority self-check complete -
     11 passed, 0 failed`; build check D world save seq 1608 -> 1609; `build self-check complete
     - 4 passed, 0 failed`; `demolish self-check complete - 3 passed, 0 failed`.
   - 45 s: `LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.` and
     `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.`
   The packaged `-lfautotest` process does not self-exit; stopped by command line after the
   `[SYSTEM]` announcement.
3. **Real-renderer capture** (`-lfvisualqa -windowed -unattended -nosplash`,
   `.git/pkg92_visualqa.log`): 5 fresh PNGs 640x480 written 19:30:35-19:30:49,
   `LFVisualCapture: done - 5 shot(s) requested`, `RequestExit(0)`.

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | LFQA_01_spawn_ground | 77.9 | 80.0 | 49.5 | 175 |
   | LFQA_02_basin_wide | 96.8 | 77.9 | 37.7 | 142 |
   | LFQA_03_ferrite_close | 113.2 | 71.3 | 26.9 | 104 |
   | LFQA_04_scenery_line | 79.4 | 79.8 | 48.2 | 144 |
   | LFQA_05_from_range | 83.5 | 77.4 | 44.7 | 107 |

   (Pillow stats via `.git/imgstats2.py`; images not viewed - no image input.)

## New in this package vs the 17:56 one

- T-081/T-083 Field Medkit: craftable consumable (2 FerriteShard at the workbench, max 5), H use,
  server RPCs, authority check 12, HUD resource line showing carried medkits and H hint.
- T-082 ops report docs (tool in repo; not part of the game binary).
- T-078 documentation set and T-084/T-085 docs (repo only).

## Limits

- Development build verified on this machine against the local Docker stack; no clean-machine or
  installer test.
- Screenshots 640x480, pixel statistics only (images not viewed).
- `-lfautotest` ignores the persisted event schedule (T-079); the packaged run shows the default
  45 s Aether Bloom.
- The 2-client harness on this binary was not re-run here (the concurrent agent's T-085 note says
  the attempted 5-client run did not pass because the 5th client started too slowly; a 26-gate
  2-client run passed at round 89 on the 17:39 binary).
- Test world document after these runs: seq 1609, 2-3 structures, 6 settlements (test artifacts).
