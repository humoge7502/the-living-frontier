# 2026-12-29 - Packaged candidate refreshed; packaged self-check exposed a fresh-character demolish-range bug (fixed)

## Why

The packaged `Dist\Windows` candidate was from T-086 (real exe 18:19:59, pak 19:01:49). Since
then a large amount of gameplay and UI had landed in `HEAD`: the fifth mission, HUD world-event
countdown, character-sheet consumables/respawn sections, the Aether Beacon (build, persistence,
respawn anchor), the Frontier Supply Terminal, chat mute commands, chat archive moderation and
the wildlife feed/sleep + herd-alarm AI. A refresh with full packaged verification was due.

## What happened

### Package 1 (pre-fix)

- Built from the tree at `a784b2f` (T-103): Editor `Result: Succeeded` 87.47 s, Game up to date
  (exe 23:47:30). Old package kept as `Dist\Windows_2026-12-29_0004_prev`.
- `package_windows.ps1` -> `BUILD SUCCESSFUL`. New real exe 23:47:30, pak 00:07:42.
- **Account E2E passed** (fresh account `pkg105-451b275b45@...`, chat restored 8 lines seq 105,
  created `char_a89db1b3e09a`, loaded seq 1 -> saved seq 2, `LF AccountTest: RESULT PASS`).
- **Headless self-check FAILED** (`.git/pkg105_headless.log`):
  - `AUTHORITY CHECK 13 FAILED - typed=1 charged=1 counted=1 refunded=0`; log:
    `LF Demolish: refused ... structure 'structb_328_229_550' is 566 cm away (max 500)`
  - `AUTHORITY CHECK 14 FAILED - built=1 nearBeacon=1 (dist 180) leftDeathSpot=1 healthFull=1
    anchorRemoved=0`; because the check-13 beacon was never removed, check 14 built at the same
    2D spot on top of it (z=850) and was refused again at 628 cm
  - `authority self-check complete - 11 passed, 2 failed` (later `12 passed, 2 failed`)
  - `BUILD CHECK A FAILED - world document was never loaded`: the world document was restored
    0.37 s AFTER the check (`LF World: restored 1 structure(s) ... seq 1772` at 18:45:00.480,
    check at 18:45:00.111).

### Root cause of the checks 13/14 failure

`TryDemolishTarget` compared **3D** distance (`InteractRangeCm + 150`), while the build gate
`TryBuildAtType` compares **2D** distance. `FindBuildSite()` traces down from above and can seat
a structure several metres above the pawn's feet. The packaged run used a **brand-new character**
(`Pilot-DAB4637A`, `new character`, no Survey Scanner, so InteractRange 350 -> max 500), while
the earlier dev runs used `char_Krishna-81EB8CE19089` with `scanner=yes` (max 800). The fresh
character built a beacon at a raised site (z=550, 2D 400 cm) and could not demolish it (3D 566).
The beacon also carried fake `hasScanner=true` after the run because the discovery check grants
the scanner at 14 s - after the authority check at 8 s. So the check was silently passing only
for established characters.

### Fix

`Game/Source/LFGameplay/Private/LivingFrontierCharacter.cpp` `TryDemolishTarget`: the range gate
now uses `FVector::Dist2D`, exactly like the build gate, with a comment explaining why
(structure on raised ground buildable but not demolishable otherwise). The change was made in
this round, built, and then landed together with the other agent's T-104 vendor-terminal commit
`85915c6` (the shared file was committed by them with both hunks; verified with
`git log -S 'Dist2D(Structure->GetActorLocation()'` -> `85915c6`).

Verification of the fix on a fresh dev character (`.git/r105_freshchar_dev.log`,
`-lfautotest` without `-lfephemeralidentity`, new nickname `Pilot-7186E36F`):
`Persistence ready ... (new character)`, `authority check 13 pass - beacon built as type 1 for 5
ferrite, demolished for a 2 ferrite refund`, `authority check 14 pass - respawned 180 cm from the
Aether Beacon ...`, `authority check 15 pass`, `authority self-check complete - 14 passed, 0
failed` (the 14 server checks), world restored 3 structures/7 settlements seq 1787.

### Package 2 (fixed)

- Source now equals `HEAD` (`85915c6` + docs T-105); exe 00:52:44 (built with the fix + the
  vendor terminal). Previous package kept as `Dist\Windows_2026-12-29_0007_prev`.
- `package_windows.ps1` -> `BUILD SUCCESSFUL`, real exe 00:52:44, pak 01:06:57, bootstrap
  01:06:54. No saved config in the package -> fresh identity.
- **Headless self-check** (`.git/pkg105b_headless.log`, fresh character `Pilot-EB02B67D`,
  `new character`): **all green** -
  - `LF position guard self-check: PASS`
  - `LF Chat: restored 8 archived line(s) from the chat archive (seq 108).`
  - `authority check 12 pass ... 13 pass ... 14 pass ... 15 pass ... 16 pass` (Field Medkit,
    Beacon build/refund, Beacon respawn anchor, restored type inference, Supply Terminal medkit
    purchase)
  - `authority self-check complete - 14 passed, 0 failed` (later `15 passed, 0 failed` after
    build checks)
  - `LF World: restored 3 structure(s) and 7 settlement(s) from the world document (seq 1788)`
    - loaded in time this run
  - `build check A pass - world document loaded`, `build check B pass`, build at
    `V(X=-672.85, Y=1909.57, Z=448.15)` -> `struct_-673_1910_448`, `build check C pass`,
    `build check D pass - building issued a world save (seq 1789 -> 1790)`,
    `build self-check complete - 4 passed, 0 failed`, `demolish self-check complete - 3 passed,
    0 failed`
  - `LF Mission: 'First Light' ...`, `LF Mission: 'Foothold' ...`
  - `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at ~45 s.
- **Account E2E** (`.git/pkg105b_account.log`): fresh account `pkg105b-b2efbc9a14@...`
  (user `a5c68a10-...`): PASS sign-in, created `Pathfinder` `char_a5b792f14828`, `loaded seq 1`
  -> `saved seq 2`, `LF AccountTest: RESULT PASS`.
- **Visual capture** (`.git/pkg105b_visualqa.log`): `LFVisualCapture: done - 5 shot(s) requested`,
  `RequestExit(0)`; 5 fresh 640x480 PNGs at 01:12:59–01:13:13 in
  `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`. Pixel stats:
  meanLuma 78.6 / 96.8 / 113.2 / 79.3 / 83.5, sd 77–80, distinct4bit 103–165 - non-degenerate.

### The build-check-A race

The first packaged run's world doc load completed 0.37 s after the fixed 22 s
`RunBuildPersistSelfCheck` timer, so `!HasLoadedWorld()` failed check A and returned. The second
packaged run restored the world at ~8 s and check A passed. Recorded as KI-036 (minor test
flakiness; no wait/retry exists in the self-check). Root cause of the slow load on that one run
was not established; the dev fresh run restored at ~8 s as well.

## Limits / notes

- The package was verified in this dev environment only (same machine, dev Nakama, local
  account E2E) - not on a clean machine; the dedicated-server target still does not exist
  (KI-007). No GPU performance measurement was taken this round; `-nullrhi` for E2E/self-check.
- The 2D demolish gate deliberately allows demolishing a structure that is directly above/below
  the pawn within the horizontal interact range (≤ InteractRangeCm + 150), consistent with the
  build gate; it remains a bounded horizontal range check.
- Both package runs were on the same machine while another agent was working in the same tree;
  the second package was made after the tree was clean (`HEAD 85915c6`, docs-only T-105 on top).
- The first (pre-fix) package was deleted by the backup rename and kept as
  `Dist\Windows_2026-12-29_0007_prev` (that one is the pre-fix build made at 00:07);
  `Dist\Windows_2026-12-29_0004_prev` is the earlier T-086 package. Older backups remain.
- Account E2E test's screenshot capture/visual QA did not include UI overlay shots of the new
  panels; the visual capture remains the standard 5 scene shots.
