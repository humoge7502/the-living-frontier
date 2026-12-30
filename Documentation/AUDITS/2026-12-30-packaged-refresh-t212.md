# Packaged refresh of the T-212 candidate + packaged verification (T-214) — 2026-12-30

`Dist\Windows` repackaged at 17:39 (`Tools/build-tools/package_windows.ps1`, `.git/package_r133.log`:
`BUILD SUCCESSFUL`, `AutomationTool exiting with ExitCode=0 (Success)`); the previous package is kept
as `Dist\Windows_2026-12-30_1715_prev`.

- `Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe` — 17:08:54, 292,406,272 bytes,
  SHA-256 `c67fc6abb114ef5290a779da83adffce74a6f5832b411ad5b9bf50ae7068c38f` — byte-identical to the
  dev `Game\Binaries\Win64\LivingFrontier.exe` (same hash).
- `Dist\Windows\LivingFrontier\Content\Paks\LivingFrontier-Windows.pak` — 17:39, 10,245,158 bytes.
  First package that contains the T-212 UI render fix (all 12 UMG widgets) and the T-212 art pass.

## Packaged verification (logs in `.git/`)

1. **Account E2E** `-lfaccounttest` (`.git/pkg212_account.log`): PASS — sign-in, character list (0),
   create character `char_cacd1ef422d8` ("Pathfinder"), persistence ready `loaded seq 1`, save landed
   `saved seq 2`, `LF AccountTest: RESULT PASS (character char_cacd1ef422d8)`.
2. **Visual QA** `-lfvisualqa` (`.git/pkg212_visualqa.log`): 7 shots at 1280x720 (01–05 world only,
   `06_spawn_hud` and `07_inventory_panel` with `ui=yes`), `LFVisualCapture: done - 7 shot(s)
   requested into ../../../LivingFrontier/Saved/Screenshots/Windows`. Frames in
   `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows\LFQA_*.png` (17:55).
3. **Headless self-checks** `-lfautotest` (`.git/pkg212_headless.log`, 17:42–18:10, **0** Fatal/Ensure
   lines):
   - world restored: 9 structure(s) and 9 settlement(s) from the world document (seq 2456);
   - authority self-check **19 passed / 0 failed** (checks 1–9, 11–20);
   - build self-check **4 passed / 0 failed** (world save seq 2458);
   - demolish self-check **3 passed / 0 failed**;
   - discovery self-check **3 passed / 0 failed** (A–C; D skipped — single process, no second
     character with an empty journal);
   - First Light and Foothold completed and announced; Aether Bloom and Salvage Rush each ran their
     45 s window and ended on schedule (the process was left ticking ~28 min, so the cycle repeated).

## Not asserted

- The 17:55 packaged frames were not re-reviewed with vision analysis in this task (the dev-exe
  set of the same 7 shots was reviewed in T-212; same exe, same shot list).
- 2-client harness on this packaged build was not rerun (last packaged 2-client 27/27 was exe
  13:59:24, T-200).
- 15-client remains dev-exe only (T-196). 25-client remains not reached (KI-004).
- A packaged `-lfautotest` headless run does not self-terminate; it kept ticking until stopped.
