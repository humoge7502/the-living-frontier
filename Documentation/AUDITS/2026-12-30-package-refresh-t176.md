# 2026-12-30 - Packaged candidate refreshed and verified (T-178, exe 03:12:50 / pak 10:18:57)

## Why

The previous candidate (T-173 package: exe 02:08:03, pak 02:25:28) predated T-169..T-176:

- T-169 KI-040 harness fix (trade check flushes mission rewards, pauses mission ticks)
- T-171 `S_Music` music loop (the 13th audio asset, new cooked content)
- T-174 HUD `Next contract:` line, T-175 character sheet `Contracts completed: N / total`
- **T-176 / KI-041** - the demolish self-check G knockback fix: the T-173 package's own headless
  self-check had recorded **demolish 2 passed / 1 failed** (a predator lunge launched the pawn
  1137 cm from the built structure before the 500 cm gate).

This refresh brings `Dist\Windows` up to the tree at `a09cf94` (T-176) and re-runs the packaged
verification suite, including the previously failing demolish check.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-30_1025_prev` (exe 02:08:03, pak 02:25:28).
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, `AutomationTool exiting with
   ExitCode=0 (Success)`. New real exe **03:12:50**, `LivingFrontier-Windows.pak` **10:18:57**
   (9.8 MB). Tree at HEAD `a09cf94` (T-176), no tracked modifications (only untracked `.agents/`).
3. **Cooked audio**: 13 assets (`.uasset`), including the re-cooked `S_Music` at 10:18:44.

## Verification on the refreshed package (executed 2026-12-30 local; log times UTC)

### 1. Headless self-check (`.git/pkg177_headless.log`, `-lfautotest -nullrhi`, fresh profile)

- `LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)`
- `LF Chat: restored 8 archived line(s) from the chat archive (seq 324).`
- Authority checks 12..20 pass; `authority self-check complete - 18 passed, 0 failed.` then after
  the build checks `... - 19 passed, 0 failed.`
- `LF World: restored 8 structure(s) and 9 settlement(s) from the world document (seq 2286).`
- `build check A pass - world document loaded (8 structure(s) restored at boot)`, `B pass`,
  `C pass - structure 'struct_552_606_748' built at V(X=552.08, Y=606.31, Z=748.15)`,
  `D pass - building issued a world save (seq 2287 -> 2288)`;
  `build self-check complete - 4 passed, 0 failed (world save seq 2288).`
- **Demolish**: `check E pass - non-owner refused, structure still standing`, `F pass - owner
  removed the structure`, **`G pass - built structure 'struct_552_606_748' removed by its owner
  (refund 4 ferrite)`**, `demolish self-check complete - 3 passed, 0 failed.` (The T-173 package
  had recorded 2 passed, 1 failed here.)
- `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at 04:57:49 UTC and
  `[SYSTEM] Aether Bloom has ended - ferrite yield is back to normal.` at 04:58:19.
- Discovery: `check A pass` (out-of-range refused), `check B pass` (Site_Basin_Anomaly, journal
  0 -> 1, credits 5 -> 45), `check C pass`, `check D skipped - no second connected character`
  (single player), `discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s)).`
- Missions: `First Light` completed (+25 cr / +40 XP) and `Foothold` completed (+40 cr / +60 XP).
- **0** `Fatal error` / `Ensure condition` lines.

### 2. Account E2E (`.git/pkg177_account.log`, fresh account)

- Email `pkg177-9505c3fb31@livingfrontier.local`, user `7e13c449-cde9-4165-a66e-d95d4db6f768`.
- `PASS sign-in`, `PASS character list`, `has 0 character(s)`, `created character 'Pathfinder'
  (char_e0c44f6c64e2)`, `PASS create character`; `Restored char_e0c44f6c64e2: 0 stack(s),
  scanner=no, credits=0, level=1 xp=0, seq 1`; `PASS persistence ready ... loaded seq 1`;
  `Save OK for char_e0c44f6c64e2: saved seq 2 (applied=yes duplicate=no)`;
  `PASS account save landed - stored seq 2, status 'saved seq 2'`; `LF AccountTest: RESULT PASS
  (character char_e0c44f6c64e2).`

### 3. Visual QA (`.git/pkg177_visualqa.log`, `-lfvisualqa`, self-exited code 0)

- `LFVisualCapture: done - 5 shot(s)`, exit code 0; 5 fresh 640x480 PNGs at 10:38:37-10:38:51
  local in `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`.
- Pixel stats (`.git/imgstats2.py`): meanLuma 80.4 / 96.8 / 113.2 / 79.4 / 83.5, sd 71-80,
  distinct4bit 104-163, dark% 27-48 - non-degenerate and essentially identical to the previous
  capture.

## Limits / notes

- All packaged runs used `-nullrhi` (headless / account) or a windowed `-lfvisualqa` capture;
  audio was not listened to (`-nosound` on headless/account) - the 13 cooked sounds are evidenced
  by cooked content + code/tests, not by a listening test.
- Verified in the dev environment only (local Nakama on the same machine); no clean-machine test,
  no installer. Dedicated-server target still absent (KI-007).
- The packaged binary was not run through the 2-client harness; latest dev-exe harness evidence is
  26/26 / authority 19/0 with demolish 3/0 (`.git/harness_r126.md`) and the other agent's 5/10
  client runs 26/26 (T-173 docs). The other agent's T-177 (`d7b42da`, scaling re-validation
  record and KI-042 trade-wait limitation, docs only) and their current reporter WIP are not in
  this package.
- Single-player headless covered discovery checks A/B/C only (D..G need another connected
  character and skip with a warning).
- The visual capture takes world shots only; the settings panel is not pictured.
- World document state: 8 structures / 9 settlements, seq 2286 -> 2288 (shared dev test data,
  not a clean world).
