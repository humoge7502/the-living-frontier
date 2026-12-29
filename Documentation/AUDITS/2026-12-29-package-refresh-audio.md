# 2026-12-29 - Packaged candidate refreshed with S_Hurt/S_Craft audio (and T-112..T-118 features)

## Why

The `Dist\Windows` candidate verified earlier on 2026-12-29 (exe 00:52:44, pak 01:06:57) predated
the sound-volume setting, the `S_Build` hook and the two new sounds (`S_Hurt`, `S_Craft`), plus
the other agent's T-112..T-118 work (map beacon markers, Ferrite cache kiosk, HUD beacon
objective, inventory structures list, beacon respawn-anchor prompt). It also did not contain the
new audio assets in its cooked pak, so the packaged game could not play them.

## What was done

1. **Builds**: Editor `Result: Succeeded` 311.45 s (a full editor rebuild after the asset import);
   Game target `Target is up to date` -> the Game exe was linked by the concurrent agent's build
   at **07:28:00** (includes the T-117 header + the other agent's T-118 HUD prompt change).
2. **Previous package** kept as `Dist\Windows_2026-12-29_0107_prev` (the earlier 01:06 build);
   older backups remain (`_2026-12-29_0004_prev` = T-086 package, `_2026-12-29_0007_prev` =
   pre-demolish-fix build).
3. **`Tools/build-tools/package_windows.ps1`** -> `BUILD SUCCESSFUL`, `AutomationTool exiting with
   ExitCode=0`. New real exe **07:28:00**, new `LivingFrontier-Windows.pak` **07:37:03**.
4. **Cooked content**: `Game\Saved\Cooked\Windows\LivingFrontier\Content\Audio` now holds all
   **8** audio assets (`S_Hurt.uasset`, `S_Craft.uasset` new; the other six re-imported, all
   timestamped 07:36:55). The package had no saved config -> fresh identity for the packaged run.

## Verification on the refreshed package (executed 2026-12-29)

- **Headless self-check** (`.git/pkg109_headless.log`, `-lfautotest -nullrhi`, fresh character
  `Pilot-8F5BC934`, new character):
  - `LF position guard self-check: PASS`
  - `LF Chat: restored 8 archived line(s) from the chat archive (seq 138).`
  - `authority check 12 pass ... 13 pass ... 14 pass ... 15 pass ... 16 pass ... 17 pass ...
    18 pass` (Field Medkit; beacon build/refund; beacon respawn anchor; restored type inference;
    supply terminal purchase; supply terminal carried-cap refusal; Ferrite cache kiosk)
  - `authority self-check complete - 16 passed, 0 failed` (later `17 passed, 0 failed` after the
    build checks)
  - `LF World: restored 3 structure(s) and 7 settlement(s) from the world document (seq 1858)`
  - `build check A pass ... B pass ... C pass - structure 'struct_-673_1910_448' built at
    V(X=-672.86, Y=1909.57, Z=448.15) ... D pass - building issued a world save (seq 1859 ->
    1860)`, `build self-check complete - 4 passed, 0 failed`, `demolish self-check complete -
    3 passed, 0 failed`
  - `LF Mission: 'First Light' ...`, `LF Mission: 'Foothold' ...`
  - `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at ~45 s.
  - No load failure/warning for `S_Hurt` / `S_Craft` (only the expected
    "Audio Device Manager not initializing ... -nosound" notice).
- **Account E2E** (`.git/pkg109_account.log`): fresh account `pkg109-3d2f10d723@...`
  (user `d2f36ac4-...`): PASS sign-in, created `Pathfinder` `char_9bc3ad0c05e0`, `loaded seq 1`
  -> `saved seq 2`, `LF AccountTest: RESULT PASS`.
- **Visual capture** (`.git/pkg109_visualqa.log`): `LFVisualCapture: done - 5 shot(s)`,
  `RequestExit(0)`; 5 fresh 640x480 PNGs at 07:42:04-07:42:18 in
  `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`; pixel stats meanLuma 80.4 / 96.8 /
  113.2 / 79.3 / 83.5, sd 77-80, distinct4bit 103-160 - non-degenerate.

## Limits / notes

- The packaged sound output could not be heard in this environment: all runs used `-nullrhi
  -nosound`; evidence for the new audio is that the assets are cooked into the staged content
  and pak (timestamps / listing), the HUD code loads them without warnings, and the pure logic
  is covered by the automation test from T-114. No listening test, no spatial audio test.
- The package was built while the other agent was still editing the tree (their T-118 HUD prompt
  went in at 07:22 and was committed after the exe was linked at 07:28; no functional change
  since). The package therefore represents the tree at about T-118 + my T-117, not a single
  tagged commit.
- Verified in the dev environment only (local Nakama, same machine) - not on a clean machine;
  dedicated-server target still absent (KI-007).
- No 2-client harness was re-run on this package after the cook; the last harness evidence on a
  dev exe is 26/26 at T-114 and the packaged headless self-check above covers the authority and
  build/demolish checks.
