# 2026-12-30 - Packaged candidate refreshed on the KI-047 + T-217 widget pass; packaged 2-client harness 27/27 and 17-shot visual QA (T-218)

## Why

The previous package (T-214, exe 17:08:54, pak 17:39:33) predated the other agent's T-217
widget pass (HUD glyph outline + two-line legend, mission "pipe", chat hint, disabled-button
contrast, all-panel visual capture) and the T-216 KI-047 auth-retry fix. It had also failed the
packaged 2-client harness twice (21/27 then 22/27, T-215 / KI-047: the host's startup Nakama
auth failed with a socket error and `HandleAuthResult` never retried, leaving the host
offline and the accept/cancel wire probes without a funded "other" player). A fresh package
was needed to verify both.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-30_1955_prev`.
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0. Packaged exe
   **19:53:34** (the other agent's build of the tree containing both the T-216 KI-047 fix and
   the T-217 widget pass, which was still uncommitted WIP at packaging time and was committed
   later as `c878b17` / T-217); pak **19:59:24**. Exe SHA-256
   `271D899A0ABA5F60B0BBC83ED8D877B37F494503E8CCC7FEDAE13A1C8689ED87` = dev exe (byte-identical).
3. 13 audio assets re-cooked 19:59:16.

## Verification on the refreshed package (executed 2026-12-30 local; log times UTC)

### 1. Headless self-check (`.git/pkg216_headless.log`, `-lfautotest -nullrhi`)

- `Persistence ready for char_Pilot-07E58D24 (new character)`; authority self-check **18/0**
  then **19/0**; build **4/0** (world save seq 2493); demolish **3/0**; discovery **3/0**
  (journal 1 site, D..G single-player skip); Aether Bloom began; First Light + Foothold
  completed (+25/+40 cr); **0** fatal/ensure.

### 2. Account E2E (`.git/pkg216_account.log`, fresh account)

- Email `pkg216-09e8ca271d@livingfrontier.local`; 0 characters; create `char_df49a1ea0a0e`
  ('Pathfinder'); persistence ready `loaded seq 1`; save landed seq 2; **RESULT PASS**; exit 0.

### 3. Packaged 2-client harness (`.git/harness_pkg216.md`, report 20:07:18, 100 s)

- **27 PASS / 0 FAIL**: 2/2 joined; client ticks 109/109; authority **19/0**; RPC probe PASS;
  in-game trade PASS; all trade/chat/private-message/sprint wire probes PASS; all panel
  probes PASS; world event chat PASS. **0** fatal/ensure in server + both client logs.
- Host persistence loaded normally this run: `Persistence ready for
  char_Krishna-81EB8CE19089 (loaded seq 698)` then both clients
  (`Krishna-5EDAD1E54936`, `Krishna-45E2A4174349`). **No "Persistence auth failed" / "retry"
  line appeared**: the startup auth failure of the previous package did not recur, so the
  T-216 retry branch itself was **not exercised** by this run - the 27/27 is a real pass on the
  new package, and the previous 21/27-22/27 failure mode is not shown to be eliminated, only
  not to happen in this run. (KI-047 stays open with "fix in T-216, failing-auth verification
  pending".)
- This is the first packaged 2-client harness pass since T-200 (exe 13:59:24); the T-214
  package had failed it twice.

### 4. Visual QA (`.git/pkg216_visualqa.log`, `-lfvisualqa`, exit 0)

- **17 shots** at forced **1280x720** (16:9), `ui=no` for 01-05, `ui=yes` for 06-17:
  `06_spawn_hud`, `07_inventory_panel`, `08_map`, `09_crafting`, `10_social`,
  `11_character_sheet`, `12_settlement`, `13_mission`, `14_settings`, `15_trade`, `16_chat`,
  `17_main_menu` (the T-217 all-panel capture). Fresh 20:09:38-20:10:34, sizes 1.38-1.92 MB.
- Stats (`.git\imgstats2.py`): all 1280x720; meanLuma **93.1-119.6**; sd 24.6-75.2; dark%
  **0.0-2.5** (no letterbox bars); distinct4bit **167-299** - all non-degenerate. The
  panel shots (08-17) show higher sd and distinct values (61-75 sd), consistent with a large
  UI panel over the world.
- Not viewed by me (no image input); the other agent's T-217 audit reviews these frames
  image-by-image (HUD/Panel legibility, panel content).

## Limits / notes

- Packaged in the working tree while the other agent was still editing/testing the T-217
  widget pass (WIP uncommitted, built by them at 19:53:34; committed as c878b17 later). The
  packaged exe therefore equals that WIP build; its source content is T-217 once committed.
- KI-047 retry branch not exercised (see above) - a failing-auth run is still the outstanding
  evidence for the fix; a possible follow-up is a controlled test with the backend made
  temporarily unreachable.
- `-nullrhi` harness: no UMG tick/toast lines (unchanged). Audio not listened to; dev machine
  + local Nakama only; no installer/clean-OS test.
- World document seq 2493 dev data; single-player headless covers discovery A-C only.
