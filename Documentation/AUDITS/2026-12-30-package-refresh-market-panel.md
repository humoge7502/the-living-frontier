# 2026-12-30 - Packaged candidate refreshed on exe 21:47:00 (T-223 Frontier Exchange panel): packaged harness 27/27, 19-shot QA (T-226)

## Why

The previous package (T-222, exe 20:51:57, pak 21:40:57) predated T-223 (Frontier Exchange
in-game panel `ULFMarketWidget` + `ServerBackendRpc`, `e1adf18`... commit `d6a24aa`) and its
19th visual-QA shot. Dev exe 21:47:00 (newest source edit 21:28:06) carries it. This refresh
brings `Dist\Windows` to that binary and re-runs the packaged checks.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-30_2218_prev`.
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0. Packaged exe
   **21:47:00**, pak **22:51:42**. Exe SHA-256
   `F3311DD6566D4F291C0CB57E28091DEC5E5657C2A20C6AF96D661CE76099E251` = dev exe
   (byte-identical). 13 audio assets re-cooked ~22:43.
3. Tree at HEAD `b59b752` (T-224 truth-sync) with no tracked modifications when packaging
   started; the other agent began new WIP edits after the cook started, but the staged exe
   stayed 21:47:00.

## Verification on the refreshed package (executed 2026-12-30 local; log times UTC)

### 1. Headless self-check (`.git/pkg224_headless.log`, `-lfautotest -nullrhi`)

- `Persistence ready for char_Pilot-DD8EA25C (new character)`; authority **18/0** then
  **19/0**; build **4/0** (world save seq 2540); demolish **3/0**; discovery **3/0**
  (journal 1 site; D..G single-player skip); Aether Bloom began; First Light + Foothold
  completed; **0** fatal/ensure.

### 2. Account E2E (`.git/pkg224_account.log`, fresh account)

- `pkg224-264a3e8b9d@livingfrontier.local`, 0 characters; created `char_d2d3f82e42b3`
  ('Pathfinder'); persistence ready `loaded seq 1`; save landed seq 2; **RESULT PASS**;
  exit 0.

### 3. Packaged 2-client harness (`.git/harness_pkg224.md`, report 23:03:34, 100 s)

- **27 PASS / 0 FAIL**: 2/2 joined, authority 19/0, RPC probe PASS, in-game trade PASS,
  trade/chat/private-message/sprint wire probes PASS, all panel probes PASS, world event
  chat PASS; **0** fatal/ensure in server and both client logs.
- Host persistence loaded (`Persistence ready for char_Krishna-81EB8CE19089 (loaded seq
  713)`), then clients. No `Persistence auth failed` line this run; the retry logic is
  verified separately on the dev exe (T-221 controlled auth-failure test, 27/27).

### 4. Visual QA (`.git/pkg224_visualqa.log`, `-lfvisualqa`, exit 0)

- **19 shots** at 1280x720 (16:9), fresh 23:06:52-23:07:55, 1.34-1.92 MB: world 01-05,
  HUD 06, inventory 07, map 08, crafting 09, social 10, character sheet 11, settlement 12,
  mission 13, settings 14, trade 15, chat 16, main menu 17, guild panel 18 and **new
  19_market_panel** (T-223).
- Stats (imgstats2): n=19, all 1280x720; meanLuma **93.5-124.0**; sd 24.6-75.4; dark%
  **0-2** (no letterboxing); distinct4bit **157-297** - non-degenerate. Not viewed by me
  (no image input); the T-223 audit reviews the market panel frame.

## Limits / notes

- Packaged harness passed without an auth failure; the packaged exe with a stopped Nakama at
  startup was not run.
- The other agent's new WIP (chat/guild/main-menu/market widgets) after packaging is not in
  this package.
- World document seq 2540 (dev data); `-nullrhi` harness: no UMG tick lines; audio not
  listened; dev machine + local Nakama only; no installer/clean-OS test.
