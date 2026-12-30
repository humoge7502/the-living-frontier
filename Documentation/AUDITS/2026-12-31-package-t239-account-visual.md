# 2026-12-31 - T-239 package verification completed: account E2E + 19-shot visual QA on exe 02:22:39 (T-240)

## Why

The T-239 package refresh (exe 02:22:39, pak 02:35:50) was verified with the packaged headless
self-check (authority 18/0 then 19/0, build 4/0) and the packaged 2-client harness (29/29 on the
retry after a transient backend socket blip), but its audit recorded that the account E2E and
the `-lfvisualqa` capture had **not** been re-run on that exe (they had passed on the previous
exe 01:51:40 package). This round closes that gap on the same package files.

## What was run (package unchanged: exe 02:22:39, SHA-256 `A94B1DBC...`, pak 02:35:50)

### Account E2E (`.git/pkg239_account.log`)

`Dist\Windows\LivingFrontier.exe LandingBasin -lfaccounttest=<fresh> -nullrhi -unattended
-nosound -windowed -ResX=640 -ResY=480 -log -abslog=...`:

- fresh `pkg239-de2ab147f5@livingfrontier.local`; `PASS sign-in`, `PASS character list`,
  `PASS create character` -> `char_f7e54ad6d844` ('Pathfinder'); `PASS persistence ready ...,
  'loaded seq 1'`; `PASS account save landed - stored seq 2`; **`LF AccountTest: RESULT PASS
  (character char_f7e54ad6d844)`**; exit code 0.

### Visual QA (`.git/pkg239_visualqa.log`, `-lfvisualqa`, exit 0)

- **19 shots** at 1280x720 (16:9), fresh 02:59:56-03:01:01: world 01-05, HUD 06, inventory 07,
  map 08, crafting 09, social 10, character sheet 11, settlement 12, mission 13, settings 14,
  trade 15, chat 16, main menu 17, guild panel 18, market panel 19.
- Stats: n=19, all 1280x720; meanLuma **93.5-117.1**; sd 24.6-75.3; dark% **0-2.2**;
  distinct4bit **158-298** - non-degenerate, in line with the previous package's 19-shot set
  (93.5-117 / 157-300). Not viewed by me (no image input).

## Result

The T-239 package (exe 02:22:39) now has the full packaged verification set: headless self-check
(18/0 then 19/0, build 4/0, demolish 3/0, discovery 3/0, 0 fatal/ensure - T-239), packaged
2-client harness 29/29 (T-239 retry), account E2E RESULT PASS (this round), visual QA 19 shots
(this round). Limits unchanged: dev machine + local Nakama only, no installer/clean-OS test,
audio not listened, rendered harness/perf (T-229) and clean-path test (T-231) were on the
earlier exe 23:01:23 package.
