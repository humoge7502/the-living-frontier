# 2026-12-29 - Packaged candidate refreshed and verified (T-147, exe 12:02:44 / pak 12:14:41)

## Why

The T-136 candidate (real exe 09:33:24, pak 09:44:22) predated T-137..T-146: the discovery
self-check retry/fallback (KI-037 resolved), per-character discovery (T-146), authority checks
19 (insufficient credits) and 20 (non-owner demolition), HUD/character-sheet discovery totals
(T-139/T-140), rebindable panel shortcuts (T-144) and the trade reload flush fix (T-145). This
refresh brings the Windows candidate up to the tree at `10d4404` and re-runs the packaged
verification suite.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-29_1215_prev` (T-136 candidate: exe 09:33:24,
   pak 09:44:22).
2. `Tools/build-tools/package_windows.ps1` (background job, no `-build` step): `BUILD SUCCESSFUL`,
   `AutomationTool exiting with ExitCode=0 (Success)`, `Packaged: C:\Users\shubh\game\Dist\Windows`.
3. Package artefacts: real exe **12:02:44** (the Game target link built on the current tree),
   `LivingFrontier-Windows.pak` **12:14:41** (9.8 MB). Tree at packaging time: HEAD `10d4404`
   with no tracked modifications (the other agent committed T-146 docs `40450a4` during the
   packaging; their later `LFAutoTestReporter.{h,cpp}` WIP is uncommitted and NOT in the package).

## Verification on the refreshed package (executed 2026-12-29 local)

### 1. Headless self-check (`.git/pkg147_headless.log`, `-lfautotest -nullrhi`, fresh profile)

- `LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)`
- `LF Chat: restored 8 archived line(s) from the chat archive (seq 210).`
- Authority checks **12..20** pass: Field Medkit heal 90->120; beacon built type 1 for 5 ferrite,
  demolished for 2 ferrite refund; respawned 180 cm from the Aether Beacon; restored ids infer
  structb_->Beacon / struct_->Habitat; supply terminal sold a Field Medkit 30 credits; refused at
  the carried cap; Ferrite cache kiosk 5 Ferrite Shard for 20 credits; **check 19** supply terminal
  refused the medkit purchase with insufficient credits and nothing moved; **check 20** non-owner
  demolish refused in range, structure standing, no FerriteShard refund.
- `authority self-check complete - 18 passed, 0 failed.` then after the build checks
  `authority self-check complete - 19 passed, 0 failed.`
- `LF World: restored 5 structure(s) and 7 settlement(s) from the world document (seq 2031).`
- Discovery: `check A pass` (out-of-range scan refused), `check B pass` (Site_Basin_Anomaly
  recorded, journal 0 -> 1, credits 5 -> 45), `check C pass` (repeat scan paid nothing),
  `check D skipped - no second connected character with an empty journal` (single player headless
  run, expected), `discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s))`.
- `LF Mission: 'First Light' (mission_first_light) completed ... +25 credits, +40 XP.`
- `build check A pass - world document loaded (5 structure(s) restored at boot).`
  `build self-check complete - 4 passed, 0 failed (world save seq 2033).`
- Demolish: `check E pass - non-owner refused, structure still standing`, `check F pass - owner
  removed the structure`, `demolish self-check complete - 3 passed, 0 failed.`
- `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at 06:46:43 (about 33 s
  after the log start at 06:46:10).
- No `Fatal error` / `Ensure condition` lines.

### 2. Account E2E (`.git/pkg147_account.log`, fresh account)

- Email `pkg147-16402694fe@livingfrontier.local`, user `e24e78f3-84be-40cd-8dad-1086597e49e9`.
- `PASS sign-in`, `PASS character list`, `account ... has 0 character(s)`,
  `created character 'Pathfinder' (char_264c96623042)`, `PASS create character`, session handed
  to the server and used for persistence.
- `Restored char_264c96623042: 0 stack(s), scanner=no, credits=0, level=1 xp=0, seq 1`;
  `PASS persistence ready ... status 'loaded seq 1'`;
  `Save OK for char_264c96623042: saved seq 2 (applied=yes duplicate=no)`;
  `PASS account save landed - stored seq 2, status 'saved seq 2'`;
  `LF AccountTest: RESULT PASS (character char_264c96623042).`

### 3. Visual QA (`.git/pkg147_visualqa.log`, `-lfvisualqa`, self-exited code 0)

- `LFVisualCapture: done - 5 shot(s)`, exit code 0; 5 fresh 640x480 PNGs at 12:19:27-12:19:41 in
  `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`.
- Pixel stats (`.git/imgstats2.py`): meanLuma 80.4 / 96.8 / 113.2 / 79.1 / 83.5, sd 71-80,
  distinct4bit 103-164, dark% 27-48 - non-degenerate and essentially identical to the T-136
  capture.

## Limits / notes

- All packaged runs used `-nullrhi` (headless / account) or a windowed `-lfvisualqa` capture;
  audio was not listened to (`-nosound` on headless/account) - audio evidence remains cooked
  assets + code/tests, not a listening test.
- Verified in the dev environment only (local Nakama on the same machine); no clean-machine test,
  no installer. Dedicated-server target still absent (KI-007).
- The packaged binary was not run through the 2-client harness (the harness runs the dev exe);
  it was covered by the headless self-check above. The latest 2-client harness evidence is
  26/26 / authority 19/0 on the 11:49:02 dev exe (T-145, `.git/harness_r115_rebind4.md`,
  `.git/harness_r115_tradefix.md`); the dev exe at 12:02:44 was rebuilt by the other agent
  during this round and was not harnessed by me.
- The rebindable panel shortcuts' key-capture UI is still not exercised by an automated UI test
  (see T-144 audit); the settings panel was not captured in the visual QA (the capture script
  takes world shots only).
- World document state at the headless run: 5 structures / 7 settlements, seq 2031 -> 2033 after
  build checks (shared dev test data, not a clean world).
