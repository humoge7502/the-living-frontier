# 2026-12-31 - Packaged candidate refreshed on exe 00:37:13 (T-232 guild kick): packaged harness 27/27, 19-shot QA (T-234)

## Why

The previous package (T-228, exe 23:01:23, pak 23:39:31) predated T-232 (Frontier Guilds kick from
the panel: `publicGuild` member userId, module v9, numbered member rows, KICK A MEMBER section;
`ebd9bfd`). Dev exe **00:37:13** (newest source edit 00:35:07) carries it. This refresh brings
`Dist\Windows` up to that binary and re-runs the packaged checks.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-31_0055_prev`.
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0. Packaged exe
   **00:37:13**, pak **00:57:48**. Exe SHA-256
   `0E3348DF9570CC6E4883EC49B315A292C835C0BE1A786A6F3ACCDD1B4FB0187D` = dev exe
   (byte-identical). 13 audio assets re-cooked ~00:57:41.
3. Tree at HEAD `608a339` (T-233 docs) with no tracked modifications.

## Verification on the refreshed package (executed 2026-12-31 local; log times UTC)

### 1. Headless self-check (`.git/pkg234_headless.log`, `-lfautotest -nullrhi`)

- `Persistence ready for char_Pilot-FC6FF4AE (new character)`; authority **18/0** then
  **19/0**; build **4/0** (world save seq 2595); demolish **3/0**; discovery **3/0**
  (journal 1 site; D..G single-player skip); Aether Bloom began; First Light + Foothold
  completed; **0** fatal/ensure.

### 2. Account E2E (`.git/pkg234_account.log`, fresh account)

- `pkg234-c057df82e1@livingfrontier.local`, 0 characters; created `char_3a9e171f087c`
  ('Pathfinder'); persistence ready `loaded seq 1`; save landed seq 2; **RESULT PASS**;
  exit 0.

### 3. Packaged 2-client harness (`.git/harness_pkg234.md`, report 01:05:43, 100 s)

- **27 PASS / 0 FAIL**: 2/2 joined, authority 19/0, RPC probe PASS, in-game trade PASS, all
  trade/chat/private-message/sprint wire probes PASS, all panel probes PASS, world event chat
  PASS; **0** fatal/ensure in the server and both client logs.
- Host persistence loaded (`Persistence ready for char_Krishna-81EB8CE19089 (loaded seq
  728)`), then both clients. No `Persistence auth failed` line this run (the retry path is
  verified on the dev exe by T-221).

### 4. Visual QA (`.git/pkg234_visualqa.log`, `-lfvisualqa`, exit 0)

- **19 shots** at 1280x720 (16:9), fresh 01:06:31-01:07:34: world 01-05, HUD 06, inventory
  07, map 08, crafting 09, social 10, character sheet 11, settlement 12, mission 13,
  settings 14, trade 15, chat 16, main menu 17, guild panel 18, market panel 19.
- Stats: n=19, all 1280x720; meanLuma **93.5-117**; sd 24.6-75.4; dark% **0-2.3**;
  distinct4bit **157-300** - non-degenerate. Not viewed by me (no image input); the T-232
  guild panel changes (member rows / KICK A MEMBER) are a pixel diff inside shot 18 and were
  not image-reviewed here.

## Limits / notes

- Packaged harness passed without an auth failure; the packaged exe with a stopped Nakama at
  startup was not run.
- World document seq 2595 (dev data); `-nullrhi` harness: no UMG tick lines; audio not
  listened; dev machine + local Nakama only; no installer/clean-OS test.
- The rendered packaged harness / perf numbers were measured on the previous package
  (T-229, exe 23:01:23); not re-run on this exe.
