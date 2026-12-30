# 2026-12-30 - Packaged candidate refreshed on the terrain/art world (T-199, exe 13:59:24 / pak 14:36:34)

## Why

The previous candidate (T-178 package: exe 03:12:50, pak 10:18:57) predated T-179..T-198 and the
terrain/art foundation: the T-195 `SM_BasinTerrain` heightfield + spawn pad (flat-slab ground
removed), sky atmosphere / fog / post-process, grounded props, the 15-client scaling
re-validation, guilds and economy rate limits, the private-message HUD toast, and the
T-187 respawn toast. This refresh brings `Dist\Windows` up to the tree as of `d28d075` and
re-runs the packaged verification suite on the actual output.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-30_1430_1430_prev` (exe 03:12:50, pak 10:18:57).
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, `AutomationTool exiting with
   ExitCode=0 (Success)`. New packaged real exe **13:59:24**, `LivingFrontier-Windows.pak`
   **14:36:34** (pak 10,245,158 bytes). The staged Game exe is the same 13:59:24 binary the
   other agent's T-194 2-client harness (27/27) and T-196 15-client re-validation (27/27) ran,
   and it post-dates the committed T-195 terrain/spawn-pad source (13:54:12).
3. **Cooked audio**: 13 assets in `Game\Saved\Cooked\Windows\...\Content\Audio` (all
   re-cooked 14:36:14-14:36:17, incl. `S_Music`, `S_UI`, `S_GrazerCall`, `S_PredatorGrowl`).

## Verification on the refreshed package (executed 2026-12-30 local; log times UTC)

### 1. Headless self-check (`.git/pkg179_headless.log`, `-lfautotest -nullrhi`, fresh profile)

- `LFAutoTest SERVER: authority self-check complete - 18 passed, 0 failed.` then after the
  build checks `... - 19 passed, 0 failed.`
- `LFAutoTest SERVER: build self-check complete - 4 passed, 0 failed (world save seq 2370).`
- `LFAutoTest SERVER: demolish self-check complete - 3 passed, 0 failed.`
- `LFAutoTest SERVER: discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s)).`
  (single player: D..G skip)
- `LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.` at 09:10:03 UTC and
  `LF WorldEvent: Aether Bloom ended - ferrite yield back to x1.` at 09:10:47 UTC, both
  announced in chat.
- Missions: `'First Light' ... completed ... +25 credits, +40 XP` and
  `'Foothold' ... completed ... +40 credits, +60 XP`.
- **0** `Fatal error` / `Ensure condition` lines.

### 2. Account E2E (`.git/pkg179_account.log`, fresh account)

- Email `pkg179-4706d3ef51@livingfrontier.local`, user `570de7c4-5fc0-455d-bbde-ed518f264c2f`.
- `PASS sign-in`, `PASS character list`, `has 0 character(s)`, `PASS create character`
  (`char_9d5a52af7c5a` 'Pathfinder'); `PASS persistence ready ..., status 'loaded seq 1'`;
  `PASS account save landed - stored seq 2, status 'saved seq 2'`;
  `LF AccountTest: RESULT PASS (character char_9d5a52af7c5a).`, self-exited code 0.

### 3. Visual QA (`.git/pkg179_visualqa.log`, `-lfvisualqa`, self-exited code 0)

- `LFVisualCapture: done - 5 shot(s)`, exit code **0**; 5 fresh 640x480 PNGs at
  14:43:25-14:43:39 local in `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`
  (`LFQA_01_spawn_ground` .. `LFQA_05_from_range`), 426-487 KB each.
- Pixel stats (`.git\imgstats2.py`): meanLuma **96.9 / 94.7 / 94.3 / 98.0 / 94.1**, sd 59-66,
  dark% 24.5, distinct4bit **182 / 162 / 127 / 214 / 134** - non-degenerate, brighter than the
  T-178 capture (80.4-113.2) as expected for the new sky/terrain.

## Limits / notes

- All packaged runs used `-nullrhi` (headless / account) or a windowed `-lfvisualqa` capture;
  audio was not listened to (`-nosound` on headless/account) - the 13 cooked sounds are
  evidenced by cooked content + code/tests, not by a listening test.
- Verified in the dev environment only (local Nakama on the same machine); no clean-machine
  test, no installer. Dedicated-server target still absent (KI-007).
- **Packaged binary harnessed directly (T-200):** a 2-client 100 s harness on the actual `Dist\Windows` exe/cooked build passed **27/27 gates** (2/2 joined, ticks 119/119, authority 19/0, trade/chat/private-message wire gates PASS; report `2026-12-30-packaged-2client-harness.md`). The 15-client pass remains dev-exe only.
- Single-player headless covered discovery checks A/B/C only (D..G need another connected
  character and skip).
- Visual capture takes world shots only; the settings panel is not pictured.
- World document state: shared dev test data (seq 2370), not a clean world.
- The respawn toast (T-187) is in the exe and its harness gate is cleared (T-197), but the
  toast text itself is still not observed/logged.
---

## Independent binary identity check (T-199 supplement)
- SHA-256 of Game\Binaries\Win64\LivingFrontier.exe and Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe is identical: **74DD7C86F3E4E5243936CAC8E687D9484F82E08462C69DFEA934A709DC818CF0** (both 278.8 MB). The packaged real binary is byte-identical to the dev exe used for the 2-client 27/27 harness (T-194), 15-client 27/27 harness (T-196) and full 13/13 automation (T-198), so the code binaries are the same; this does not replace running the packaged, cooked content through the multiplayer harness (the pak/ucas content is separate from the dev tree).
- Rechecked the packaged headless log (.git/pkg179_headless.log): authority self-check 18/0 then 19/0, build 4/0, demolish 3/0, discovery 3/0 (A/B/C), position guard PASS, 0 Fatal error/Ensure condition lines. The log ends at tick 329 at 14:44:36 with no final auto-quit marker, after all the self-checks above completed; account E2E is RESULT PASS and visualqa exited 0 with 5 shots. The Failed to load aqProf.dll/VtuneApi.dll/WinPixGpuCapturer.dll lines are optional tool DLLs, not gameplay failures.
---

## Packaged 2-client harness (T-200)
- With the new optional -ExePath, -CookedLogsPath and -MapPath parameters, the harness ran against Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe and its cooked content (/Game/Maps/LandingBasin?Listen, logs in .git\pkg_harness_logs): **27/27 gates PASS**, 2/2 clients joined after 0 s, client ticks 119/119, server authority **19/0**, RPC probe PASS, In-game trade PASS, public chat + private-message wire probes PASS, all panel probes PASS, world event chat PASS. Report 2026-12-30-packaged-2client-harness.md; packaged exe SHA-256 matches dev.
- This closes the packaged-binary harness limit for 2 clients; 15-client verification remains dev exe only (T-196). First packaged attempt failed to bind because $MapPath?Listen interpolation evaluated to an empty map argument; fixed to ${MapPath}?Listen before the passing run. Limits unchanged: 25-client KI-004, dedicated-server target KI-007, no installer/clean-machine test.