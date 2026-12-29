# 2026-12-29 - Packaged candidate refreshed and verified (T-136, exe 09:33:24 / pak 09:44:22)

## Why

The previous `Dist\Windows` candidate (T-119: real exe 07:28:00, pak 07:37:03) predated the
other agent's T-120..T-134 work and my T-122/127/129/132/135 changes: chat `/who`, the 5th
mission contract test, grazer Regroup, the build self-check A world-load wait (KI-036) and the
discovery self-check fallback (KI-037, T-134). This refresh brings the release candidate up to
the tree at T-135 (`365e50d`) and re-runs the packaged verification suite.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-29_0940_prev` (T-119 candidate: exe 07:28:00,
   pak 07:37:03).
2. `Tools/build-tools/package_windows.ps1` (background job, no `-build` step): `BUILD SUCCESSFUL`,
   `AutomationTool exiting with ExitCode=0`, `Packaged: C:\Users\shubh\game\Dist\Windows`.
3. Package artefacts: real exe **09:33:24**, `LivingFrontier-Windows.pak` **09:44:22** (9.8 MB).
   The exe is the Game target link produced at 09:33:24 that already contains T-134's reporter
   change; the other agent's later `LFAutoTestReporter.{h,cpp}` WIP is uncommitted and NOT in the
   package (the package was cooked/staged after their T-134 commit `ab93df0`; no rebuild of the
   Game target happened as part of packaging).
   The tree at packaging time: HEAD `365e50d` (T-135) with no tracked modifications.

## Verification on the refreshed package (executed 2026-12-29 local)

### 1. Headless fresh-profile self-check (`.git/pkg136_headless.log`, `-lfautotest -nullrhi`)

- `LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)`
- `LF Chat: restored 8 archived line(s) from the chat archive (seq 183).`
- Authority checks 12..18 pass: Field Medkit heal 90->120; beacon built type 1 for 5 ferrite,
  demolished for 2 ferrite refund; respawned 180 cm from the Aether Beacon; restored ids infer
  structb_->Beacon / struct_->Habitat; supply terminal sold a Field Medkit 30 credits (30->0,
  medkits 0->1); refused purchase at carried cap (credits 30, medkits 5); Ferrite cache kiosk
  sold 5 Ferrite Shard for 20 credits (20->0, ferrite 0->5).
- `authority self-check complete - 16 passed, 0 failed.` then after the build checks
  `authority self-check complete - 17 passed, 0 failed.`
- `LF World: restored 4 structure(s) and 7 settlement(s) from the world document (seq 1945).`
- `discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s)).` (the T-134
  fallback letting the fresh server character still run the discovery check)
- `LF Mission: 'First Light' ... completed ... +25 credits, +40 XP.`
- `build check A pass - world document loaded (4 structure(s) restored at boot).`
  `build self-check complete - 4 passed, 0 failed (world save seq 1947).`
  `demolish self-check complete - 3 passed, 0 failed.`
- `LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.` and
  `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at ~45 s after start;
  `[SYSTEM] Aether Bloom has ended ...` 45 s later.
- No Fatal error / Ensure condition lines.

Note: the first polling attempt could not read the log while the game held it (`ReadAllText`
share lock) so the process was left running until the 140 s poll deadline and then stopped; the
log shows the complete run including the event end, so all self-checks above are from that run.

### 2. Account E2E (`.git/pkg136_account.log`, fresh account)

- Email `pkg136-f88e6fbf5c@livingfrontier.local`, user `3a4c59d8-8128-4462-8932-7c7e1d570564`.
- `LF AccountTest: PASS sign-in ()`; `PASS character list ()`; `account ... has 0 character(s)`;
  `created character 'Pathfinder' (char_2ee835fa024a)`; `PASS create character ()`; selected
  pilot, session handed to the game server and used for persistence.
- `Restored char_2ee835fa024a: 0 stack(s), scanner=no, credits=0, level=1 xp=0, seq 1`;
  `Save OK for char_2ee835fa024a: saved seq 2 (applied=yes duplicate=no)`;
  `LF AccountTest: PASS account save landed - stored seq 2, status 'saved seq 2'`;
  `LF AccountTest: RESULT PASS (character char_2ee835fa024a).`

### 3. Visual QA (`.git/pkg136_visualqa.log`, `-lfvisualqa`, self-exited code 0)

- `LFVisualCapture: done - 5 shot(s)`, `RequestExit(0)`; 5 fresh 640x480 PNGs at
  09:54:13-09:54:27 in `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`.
- Pixel stats (`.git/imgstats2.py`): meanLuma 80.4 / 96.9 / 113.2 / 79.4 / 83.5, sd 71-80,
  distinct4bit 102-162, dark% 27-48 - non-degenerate and essentially identical to the T-119
  capture.

## Limits / notes

- All packaged runs used `-nullrhi` (headless / account) or a windowed `-lfvisualqa` capture;
  audio was not listened to (`-nosound` on headless/account), so audio evidence remains
  cooked-asset presence + code/tests, not a listening test.
- Verified in the dev environment only (local Nakama on the same machine); no clean-machine test,
  no installer. Dedicated-server target still absent (KI-007).
- The harness evidence for this code state is the 2-client run on the 09:15:28 dev exe (T-135,
  `.git/harness_r114.md`, 26/26, authority 17/0); the packaged build itself was covered by the
  headless self-check above, not by a 2-client harness run on the package.
- The world document state at the time of the headless run: 4 structures / 7 settlements, seq
  1945 -> 1947 after build checks (dev/cloud Nakama shared test data; not a clean world).
