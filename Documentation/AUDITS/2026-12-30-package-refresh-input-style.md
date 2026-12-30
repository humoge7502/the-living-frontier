# 2026-12-30 - Packaged candidate refreshed on exe 23:01:23 (T-225 dark input fields): packaged harness 27/27, 19-shot QA (T-228)

## Why

The previous package (T-226, exe 21:47:00, pak 22:51:42) predated T-225 (dark input-field style
shared by all 9 text inputs, `4546a18`) and the T-227 rendered-harness perf record. Dev exe
23:01:23 (newest source edit 23:00:06) is the T-225 build; this refresh brings `Dist\Windows`
up to it and re-runs the packaged checks.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-30_2337_prev`.
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0 (fast incremental cook,
   23:37 -> 23:39). Packaged exe **23:01:23**, pak **23:39:31**. Exe SHA-256
   `C07A6CBAAD340DDBD900AC58C74697271013FDB868BD32F5CF1CEA0A5340C0CB` = dev exe
   (byte-identical). 13 audio assets re-cooked ~23:39:21.
3. Tree at HEAD `6f60c0a` (T-227 docs) with no tracked modifications.

## Verification on the refreshed package (executed 2026-12-30 local; log times UTC)

### 1. Headless self-check (`.git/pkg228_headless.log`, `-lfautotest -nullrhi`)

- `Persistence ready for char_Pilot-C3D22967 (new character)`; authority **18/0** then
  **19/0**; build **4/0** (world save seq 2561); demolish **3/0**; discovery **3/0**
  (journal 1 site; D..G single-player skip); Aether Bloom began; First Light + Foothold
  completed; **0** fatal/ensure.

### 2. Account E2E (`.git/pkg228_account.log`, fresh account)

- `pkg228-49b728df36@livingfrontier.local`, 0 characters; created `char_b77967c74de3`
  ('Pathfinder'); persistence ready `loaded seq 1`; save landed seq 2; **RESULT PASS**;
  exit 0.

### 3. Packaged 2-client harness (`.git/harness_pkg228.md`, report 23:47:50, 100 s)

- **27 PASS / 0 FAIL**: 2/2 joined, authority 19/0, RPC probe PASS, in-game trade PASS, all
  trade/chat/private-message/sprint wire probes PASS, all panel probes PASS, world event chat
  PASS; **0** fatal/ensure in the server and both client logs.
- Host persistence loaded (`Persistence ready for char_Krishna-81EB8CE19089 (loaded seq
  719)`), then both clients. No `Persistence auth failed` line this run (the retry path is
  verified on the dev exe by T-221).

### 4. Visual QA (`.git/pkg228_visualqa.log`, `-lfvisualqa`, exit 0)

- **19 shots** at 1280x720 (16:9), fresh 23:49:22-23:50:25: world 01-05, HUD 06, inventory
  07, map 08, crafting 09, social 10, character sheet 11, settlement 12, mission 13,
  settings 14, trade 15, chat 16, main menu 17, guild panel 18, market panel 19.
- Stats: n=19, all 1280x720; meanLuma **93.5-117.1**; sd 24.6-75.3; dark% **0-2.3**;
  distinct4bit **157-301** - non-degenerate. Not viewed by me (no image input); the dark
  input-field change (T-225) affects settings/chat/main-menu/trade fields - no image review
  of that change in this audit.

## Limits / notes

- Packaged harness passed without an auth failure; the packaged exe with a stopped Nakama at
  startup was not run.
- World document seq 2561 (dev data); `-nullrhi` harness: no UMG tick lines; audio not
  listened; dev machine + local Nakama only; no installer/clean-OS test.
- A rendered packaged harness / packaged-renderer frame-time measurement was not run here
  (rendered PERF numbers are dev-exe only, T-227).
