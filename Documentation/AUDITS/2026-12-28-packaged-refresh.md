# 2026-12-28 — Packaged build refreshed with the latest features (main menu, settings, stable identity, ecology)

## What was done

`Tools/build-tools/package_windows.ps1` (RunUAT BuildCookRun: cook + stage + pak + archive,
Development, no re-link) → `BUILD SUCCESSFUL`, exit 0. Output refreshed 08:51:

- `Dist\Windows\LivingFrontier\Content\Paks\LivingFrontier-Windows.pak` (10.2 MB) + `.ucas` /
  `.utoc`, `global.ucas/utoc` — all 28-12 08:51.
- `Dist\Windows\LivingFrontier.exe` + `Binaries\Win64\LivingFrontier.exe` — the working-tree binary
  built after the identity commit 3b47382 (main menu, settings panel, creature ecology,
  settlement persistence, collision fix all included).
- The previous package was overwritten in place (`Dist\Windows_2026-12-26_prev` is the older
  pre-KI-024 archive from yesterday).

## Verification of the refreshed package

1. **Headless launch** `Dist\Windows\LivingFrontier.exe /Game/Maps/LandingBasin -nullrhi
   -unattended -nosplash -nosound -nop4 -lfautotest` — log at
   `Dist\Windows\LivingFrontier\Binaries\Win64\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\pkg_check.log`:
   ```
   LF identity: created persistent nickname 'Pilot-B1661987' (stored in the per-user GameUserSettings).
   LF identity: login nickname 'Pilot-B1661987'.
   LF spawn: ... -> 'PlayerStart_0' at V(Z=250.00)
   LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)
   LF pawn spawn: ... at V(Z=250.00) (authority=1, local=1)
   LFAutoTest SERVER: authority self-check complete - 7 passed, 0 failed.
   LF World: restored 7 structure(s) and 4 settlement(s) from the world document (seq 1357).
   ```
   No `LF MainMenu` line (the `-lfautotest` exclusion works in the package). No `Error:` / `Fatal`
   lines. The packaged installation now has its own `Pilot-B1661987` identity in its own Saved
   GameUserSettings (separate from the dev build's `Pilot-7050E826` from the reconnect probe).
2. **Real-renderer capture** `Dist\Windows\LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa
   -windowed -unattended -nosplash` — exit code 0, five fresh PNGs 08:54:01–08:54:15 in
   `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`:

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | 01_spawn_ground | 93.2 | 79.0 | 39.3 | 181 |
   | 02_basin_wide | 116.2 | 70.9 | 25.2 | 142 |
   | 03_ferrite_close | 135.8 | 55.1 | 12.2 | 110 |
   | 04_scenery_line | 95.2 | 78.3 | 37.8 | 154 |
   | 05_from_range | 100.2 | 74.3 | 33.6 | 120 |

   These are the same as the previous package's numbers (differences within 1 unit / 1 colour) —
   the fixed vantage points show no visible change; the new features (moving creatures, main menu,
   settings) are not in these frames.

## Limits / not claimed

- Development configuration, not Shipping; no installer, no code signing, no clean-machine test.
- No human/input playthrough and no image judgement (headless, model has no image input) — the
  numbers only prove the frames are non-degenerate.
- Only the packaged headless self-check + capture paths were exercised on this build; the
  multi-client harness runs against `Game\Binaries\Win64` (source build), not this package.
- The packaged build's Save data lives under the stage folder
  (`...\Binaries\Win64\Game\Saved\...`), an artefact of the launcher-less stage layout.
