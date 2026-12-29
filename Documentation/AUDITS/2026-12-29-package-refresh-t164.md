# 2026-12-29 - Packaged candidate refreshed and verified (T-166, exe 22:43:59 / pak 22:56:19)

## Why

The T-156 candidate (exe 17:43:08, pak 17:45:28) predated T-157..T-164: full-survey and
mission-completion chat announcements (T-157, T-159), creature vocalisations `S_GrazerCall` /
`S_PredatorGrowl` (T-158), the Beacon of Hope mission + check G (T-160), the map `?` uncharted
marker (T-162), the `S_UI` feedback tick (T-163) and the HUD compass bearings for beacon /
vendor (T-164). Five new cooked audio assets (`S_GrazerCall`, `S_PredatorGrowl`, `S_UI` and
re-cooked `S_Footstep` etc.) were missing from the old package. This refresh brings the Windows
candidate up to the tree at `f031454` and re-runs the packaged verification suite.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-29_2250_prev` (T-156 candidate: exe 17:43:08,
   pak 17:45:28).
2. `Tools/build-tools/package_windows.ps1` (background job, no `-build` step): `BUILD SUCCESSFUL`,
   `AutomationTool exiting with ExitCode=0 (Success)`, `Packaged: C:\Users\shubh\game\Dist\Windows`.
3. Package artefacts: real exe **22:43:59**, `LivingFrontier-Windows.pak` **22:56:19** (9.8 MB).
   Tree at packaging time: HEAD `f031454` (T-164) with no tracked modifications. The other
   agent's T-165 (`f163ceb`, regression-gate record) landed after the package was built and is
   documentation only.
4. **Cooked audio**: `Game\Saved\Cooked\Windows\LivingFrontier\Content\Audio` holds **12**
   `.uasset` files (17:45 -> 22:56 re-cook), including `S_UI`, `S_GrazerCall`, `S_PredatorGrowl`
   (22:56:09) - the T-156 package predated them.

## Verification on the refreshed package (executed 2026-12-29 local; log times are UTC)

### 1. Headless self-check (`.git/pkg165_headless.log`, `-lfautotest -nullrhi`, fresh profile)

- `LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)`
- `LF Chat: restored 8 archived line(s) from the chat archive (seq 275).`
- Authority checks **12..20** pass: Field Medkit heal 90->120; beacon built type 1 for 5 ferrite,
  demolished for 2 ferrite refund; respawned 180 cm from the Aether Beacon; restored-id type
  inference; supply terminal sold a Field Medkit 30 credits; refused at the carried cap;
  Ferrite cache kiosk 5 Ferrite Shard for 20 credits; check 19 supply terminal refused the medkit
  purchase with insufficient credits and nothing moved; check 20 non-owner demolish refused in
  range, structure standing, no FerriteShard refund. `authority self-check complete - 18 passed,
  0 failed.` then after the build checks `... - 19 passed, 0 failed.`
- `LF World: restored 7 structure(s) and 8 settlement(s) from the world document (seq 2183).`
- `build check A pass - world document loaded (7 structure(s) restored at boot)`, `B pass -
  unaffordable build refused`, `C pass - structure 'struct_552_606_448' built ...`, `D pass -
  building issued a world save (seq 2184 -> 2185)`; `build self-check complete - 4 passed, 0
  failed (world save seq 2185).`
- `demolish check E pass - non-owner refused, structure still standing`, `F pass - owner removed
  the structure`, `G pass - built structure 'struct_552_606_448' removed by its owner (refund 4
  ferrite)`; `demolish self-check complete - 3 passed, 0 failed.`
- `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at 17:30:18 UTC and
  `[SYSTEM] Aether Bloom has ended - ferrite yield is back to normal.` at 17:30:53.
- Discovery: `check A pass` (out-of-range scan refused), `check B pass` (Site_Basin_Anomaly,
  journal 0 -> 1, credits 5 -> 45), `check C pass` (repeat scan paid nothing), `check D skipped -
  no second connected character with an empty journal` (single-player run; checks that need a
  second character skip), `discovery self-check complete - 3 passed, 0 failed (journal now 1
  site(s)).`
- Missions: `LF Mission: 'First Light' ... completed ... +25 credits, +40 XP.` and `'Foothold'
  ... completed ... +40 credits, +60 XP.`
- **0** `Fatal error` / `Ensure condition` lines.

### 2. Account E2E (`.git/pkg165_account.log`, fresh account)

- Email `pkg165-c311662697@livingfrontier.local`, user `ad20d6a8-fef0-4d1c-8c2d-531dd07f563b`.
- `PASS sign-in`, `PASS character list`, `has 0 character(s)`, `created character 'Pathfinder'
  (char_8868671015e4)`, `PASS create character`; `Restored char_8868671015e4: 0 stack(s),
  scanner=no, credits=0, level=1 xp=0, seq 1`; `PASS persistence ready ... loaded seq 1`;
  `Save OK for char_8868671015e4: saved seq 2 (applied=yes duplicate=no)`;
  `PASS account save landed - stored seq 2, status 'saved seq 2'`;
  `LF AccountTest: RESULT PASS (character char_8868671015e4).`; the process exited by itself
  after `requesting exit after the account test`.

### 3. Visual QA (`.git/pkg165_visualqa.log`, `-lfvisualqa`, self-exited code 0)

- `LFVisualCapture: done - 5 shot(s)`, exit code 0; 5 fresh 640x480 PNGs at 23:06:52-23:07:06
  local in `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`.
- Pixel stats (`.git/imgstats2.py`): meanLuma 80.4 / 96.8 / 113.2 / 79.3 / 83.5, sd 71-80,
  distinct4bit 104-158, dark% 27-48 - non-degenerate and essentially identical to the T-156
  capture.

## Limits / notes

- All packaged runs used `-nullrhi` (headless / account) or a windowed `-lfvisualqa` capture;
  audio was not listened to (`-nosound` on headless/account) - the new sounds are evidenced by
  cooked content + code/tests, not by a listening test.
- Verified in the dev environment only (local Nakama on the same machine); no clean-machine test,
  no installer. Dedicated-server target still absent (KI-007).
- The packaged binary was not run through the 2-client harness; latest harness evidence on the
  dev exe is 26/26 / authority 19/0 after the T-153 fix (`.git/harness_r119.md`, `_r119b.md`) and
  the other agent's T-161 5/10-client runs 26/26.
- Single-player headless ran discovery checks A/B/C only (D..G need another connected character
  and skip); a full discovery A-G run needs the 2-client harness.
- The visual capture takes world shots only; the settings panel is not pictured.
- World document state: 7 structures / 8 settlements, seq 2183 -> 2185 (shared dev test data,
  not a clean world).
