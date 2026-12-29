# 2026-12-29 - Packaged candidate refreshed and verified (T-156, exe 17:43:08 / pak 17:45:28)

## Why

The T-147 candidate (exe 12:02:44, pak 12:14:41) predated T-148..T-154: the slow-join discovery
self-check waits (KI-039, T-150), per-character discovery and check D (T-146), the full-survey
bonus + self-check E (T-152), the HUD uncharted-signal bearing (T-149), the **footstep sound
`S_Footstep`** (T-151; a new cooked audio asset the old package did not contain), the **KI-035
trade-wire probe fix** (T-153) and the **The Whole Basin capstone contract** (T-154). This
refresh brings the Windows candidate up to the tree at `07c69be` and re-runs the packaged
verification suite.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-29_1735_prev` (T-147 candidate: exe 12:02:44,
   pak 12:14:41).
2. `Tools/build-tools/package_windows.ps1` (background job, no `-build` step): `BUILD SUCCESSFUL`,
   `AutomationTool exiting with ExitCode=0 (Success)`, `Packaged: C:\Users\shubh\game\Dist\Windows`.
3. Package artefacts: real exe **17:43:08** (the Game target link built 17:18:26 on the current
   tree, staged by UAT), `LivingFrontier-Windows.pak` **17:45:28** (9.8 MB). Tree at packaging
   time: HEAD `07c69be` (T-154) with no tracked modifications. The other agent's T-155
   (`e21a164`, harness runtime check F) and their later reporter/discovery WIP were committed /
   edited after this build and are NOT in this package.
4. **Cooked audio**: `Game\Saved\Cooked\Windows\LivingFrontier\Content\Audio` now holds **9**
   sound assets (`.uasset/.ubulk/.uexp`), including **`S_Footstep`** (17:45:18) - the old T-147
   package predated T-151 and had no footstep asset.

## Verification on the refreshed package (executed 2026-12-29 local)

### 1. Headless self-check, run 1 (`.git/pkg155_headless.log`, `-lfautotest -nullrhi`, fresh profile)

- `LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)`
- `LF Chat: restored 8 archived line(s) from the chat archive (seq 243).`
- Authority checks **12..20** pass (Field Medkit, beacon build/refund, beacon respawn anchor,
  restored-id type inference, supply terminal success/cap/insufficient funds, Ferrite cache
  kiosk, non-owner demolish refused); `authority self-check complete - 18 passed, 0 failed.`
  then after the build checks `... - 19 passed, 0 failed.`
- `LF World: restored 7 structure(s) and 8 settlement(s) from the world document (seq 2118).`
- `build check A pass - world document loaded (7 structure(s) restored at boot).`
  `build self-check complete - 4 passed, 0 failed (world save seq 2120).`
- `demolish check E pass - non-owner refused, structure still standing`, `F pass - owner removed
  the structure`, `demolish self-check complete - 3 passed, 0 failed.`
- `LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.` at 12:19:32 UTC
  (~45 s after the 12:18:47 start).
- Run stopped at ~50 s (after the event line). No Fatal error / Ensure condition lines.

### 2. Headless self-check, run 2 (`.git/pkg155_headless2.log`, waited for the discovery check)

The runner waited for `discovery self-check complete`, because T-150 makes that check wait up to
80 s for a second fresh character in a single-player session.

- authority 18/0 then 19/0; `LF World: restored 7 structure(s) and 8 settlement(s) ... (seq 2122)`;
  `build check A pass (7 structure(s) restored at boot)`; `build check C pass`;
  `build check D pass (seq 2122 -> 2123)`; **`build check B skipped - pawn already holds 8 x
  FerriteShard, so the under-funded refusal cannot be isolated`** -> `build self-check complete -
  3 passed, 0 failed (world save seq 2123)`; `demolish self-check complete - 3 passed, 0 failed`.
- Aether Bloom began 12:33:46 and `ended - ferrite yield back to x1` at 12:34:31.
- Discovery: `using uncharted site 'Site_Basin_Anomaly' (journal starts at 0)`;
  `check A pass - out-of-range scan refused`; `check B pass - in-range scan recorded
  'Site_Basin_Anomaly', journal 0 -> 1, credits 5 -> 45`; `check C pass - repeat scan of a
  charted site paid nothing`; `check D skipped - no second connected character ...`;
  `discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s)).`
- Missions: `LF Mission: 'First Light' (mission_first_light) completed ... +25 credits, +40 XP.`
  and `'Foothold' (mission_foothold) completed ... +40 credits, +60 XP.`
- No Fatal error / Ensure condition lines. (Run 2's build check B skip is a harness precondition
  on the carried ferrite, not a failure: run 1 got 4/0 on the same build.)

### 3. Account E2E (`.git/pkg155_account.log`, fresh account)

- Email `pkg155-6ae1f5b259@livingfrontier.local`, user `f453a0f9-192c-4182-925d-a528e5f02a96`.
- `PASS sign-in`, `PASS character list`, `has 0 character(s)`, `created character 'Pathfinder'
  (char_dd80202f6f5c)`, `PASS create character`; `Restored char_dd80202f6f5c: 0 stack(s),
  scanner=no, credits=0, level=1 xp=0, seq 1`; `PASS persistence ready ... loaded seq 1`;
  `Save OK for char_dd80202f6f5c: saved seq 2 (applied=yes duplicate=no)`;
  `PASS account save landed - stored seq 2, status 'saved seq 2'`;
  `LF AccountTest: RESULT PASS (character char_dd80202f6f5c).`

### 4. Visual QA (`.git/pkg155_visualqa.log`, `-lfvisualqa`, self-exited code 0)

- `LFVisualCapture: done - 5 shot(s)`, exit code 0; 5 fresh 640x480 PNGs at 18:21:31-18:21:45
  local in `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`.
- Pixel stats (`.git/imgstats2.py`): meanLuma 80.2 / 95.7 / 111.5 / 78.7 / 82.6, sd 70-79,
  distinct4bit 96-170, dark% 27-48 - non-degenerate and close to the T-147 capture.

## Limits / notes

- All packaged runs used `-nullrhi` (headless / account) or a windowed `-lfvisualqa` capture;
  audio was not listened to (`-nosound` on headless/account) - the new `S_Footstep` asset is
  evidenced by cooked content + code/tests, not by a listening test.
- Verified in the dev environment only (local Nakama on the same machine); no clean-machine test,
  no installer. Dedicated-server target still absent (KI-007).
- The packaged binary was not run through the 2-client harness; latest harness evidence on the
  dev exe is 26/26 / authority 19/0 after the T-153 fix (`.git/harness_r119.md`, `_r119b.md`).
  The other agent's T-155 (runtime check F) is not in this package.
- Run 2 of the headless self-check skipped build check B (pawn carried 8 ferrite); run 1 had 4/0.
- The visual capture takes world shots only; the settings panel (with the T-144 rebind UI) is
  not pictured. The key-capture UI still has no automated UI test.
- World document state: 7 structures / 8 settlements, seq 2118 -> 2123 (shared dev test data,
  not a clean world).
