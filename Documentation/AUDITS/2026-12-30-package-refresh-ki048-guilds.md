# 2026-12-30 - Packaged candidate refreshed on exe 20:51:57 (KI-048 fix + T-220 Guilds panel): packaged harness 27/27, 18-shot QA (T-222)

## Why

The previous package (T-218, exe 19:53:34, pak 19:59:24) predated the KI-048 discovery/trade
ordering fix (T-219, `de8ce6f`) and the T-220 Frontier Guilds in-game panel (`e1adf18`, plus
the 18th visual-QA shot). The dev exe 20:51:57 (built by the other agent from the committed
tree; newest source edit 20:50:29) carries both. This refresh brings `Dist\Windows` up to
that binary and re-runs the packaged checks.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-30_2120_prev`.
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0. Packaged exe
   **20:51:57**, pak **21:40:57** (houses `LivingFrontier-Windows.ucas` 129,473,872 bytes at
   21:41:59). Exe SHA-256
   `49AD310039F904F7E51D69B07F384FD15B961603B0F39D6736D100C29C59A5C8` = dev exe
   (byte-identical). 13 audio assets re-cooked ~21:31.
3. The other agent was editing again during the cook (DefaultInput.ini, LFGameHUDWidget,
   LFGuildWidget, LFPlayerController, LFVisualCapture, LFPersistenceComponent.h); the staged
   exe is still 20:51:57 (not their newer WIP build), so the package matches the source at
   HEAD `7d3f0aa`.

## Verification on the refreshed package (executed 2026-12-30 local; log times UTC)

### 1. Headless self-check (`.git/pkg222_headless.log`, `-lfautotest -nullrhi`)

- `Persistence ready for char_Pilot-812DFE51 (new character)`; authority **18/0** then
  **19/0**; build **4/0** (world save seq 2520); demolish **3/0**; discovery **3/0**
  (journal 1 site, D..G single-player skip); Aether Bloom began; First Light + Foothold
  completed; **0** fatal/ensure.

### 2. Account E2E (`.git/pkg222_account.log`, fresh account)

- `pkg222-bdf07ce95a@livingfrontier.local`, 0 characters; created `char_9e15239f284b`
  ('Pathfinder'); persistence ready `loaded seq 1`; save landed seq 2; **RESULT PASS**;
  exit 0.

### 3. Packaged 2-client harness (`.git/harness_pkg222.md`, report 21:57:40, 100 s)

- **27 PASS / 0 FAIL**: 2/2 joined, client ticks 109/109, authority 19/0, RPC probe PASS,
  in-game trade PASS, trade accept/cancel wire probes PASS, chat + private-message wire
  PASS, sprint wire PASS, all panel probes PASS, world event chat PASS; **0** fatal/ensure in
  the server and both client logs.
- Host persistence loaded normally (`Persistence ready for char_Krishna-81EB8CE19089 (loaded
  seq 707)`), then clients `Krishna-829614304F84`, `Krishna-92071427445D`. **No
  `Persistence auth failed` line occurred this run**, so the T-216 retry branch was not
  exercised here (it is verified separately by the controlled auth-failure tests T-219 /
  T-221 on the dev exe 20:51:57, harness 27/27).

### 4. Visual QA (`.git/pkg222_visualqa.log`, `-lfvisualqa`, exit 0)

- **18 shots** at 1280x720 (16:9), `ui=no` 01-05, `ui=yes` 06-18: HUD, inventory, map,
  crafting, social, character sheet, settlement, mission, settings, trade, chat, main menu
  and **18_guild_panel** (T-220). Fresh 22:02:44-22:03:48; 1.38-1.92 MB each.
- Stats: all 1280x720; meanLuma **93.3-121.1**; dark% **0.0-2.2** (no letterboxing);
  distinct4bit **157-296** - all non-degenerate. Not viewed by me (no image input); the T-217
  audit reviews the 17-shot set face by face; the guild panel shot is new and not reviewed
  in text yet.

## Limits / notes

- Packaged harness passed without an auth failure; the retry/ordering logic is verified on
  the same binary (20:51:57) only via the dev-exe controlled tests (T-219, T-221). The
  packaged exe with a stopped Nakama at startup was not run.
- 20:51:57 includes the other agent's then-uncommitted guild-UI code (committed as T-220).
- World document seq 2520 (dev data); `-nullrhi` harness: no UMG tick lines; audio not
  listened; dev machine + local Nakama only; no installer/clean-OS test.
