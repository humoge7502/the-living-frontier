# Packaged candidate 19:43 — 2-client harness 30/30 (T-254) — 2026-12-31

`Tools/build-tools/package_windows.ps1` rebuilt `Dist/Windows` after the T-246..T-253 work and the
in-flight art pass:

- RunUAT BuildCookRun: `BUILD SUCCESSFUL`, exit 0 (`.git/package_1900.log`), `Packaged:
  C:\Users\shubh\game\Dist\Windows`. `Dist/Windows/LivingFrontier.exe` 19:43; packaged binary
  `Dist/Windows/LivingFrontier/Binaries/Win64/LivingFrontier.exe` 19:12.
- **Packaged 2-client 100 s harness: 30/30 gates PASS** (`.git/harness_pkg_1943.md`) —
  `-ExePath Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe -CookedLogsPath
  Dist\Windows\LivingFrontier\Saved\Logs`: 2/2 clients welcomed, authority self-check
  **18 passed / 0 failed**, all 30 gates green (incl. HUD controls overlay (F1), HUD scale
  accessibility, discovery F/G on the 8-contract chain, market/guild round trips).

This is the first packaged candidate that contains: HUD v2 + F1 controls overlay + reticle/target
marker (T-246..248), 12 discovery sites (T-250), the Deep Survey contract (T-252), the expired
trade escrow refund backend (T-251, backend side) and the star-dome no-collision fix (T-253)
together with the current art cook.

## Packaged visual QA (19:55)

- `-lfvisualqa` on the packaged exe: **20 shots**, exit 0 (`.git/lfqa_pkg1943.log`) into
  `Dist/Windows/LivingFrontier/Saved/Screenshots/Windows/`.
- Pixel probes on `LFQA_06_spawn_hud.png`: left HUD panel dark at (40,30) luma 76, world-event
  banner dark at (460,16) luma 85, reticle bright 2x2 centre (239) inside a dark patch (81-100)
  at x 638-641, y 357-362 — the HUD v2 column, banner and reticle render in the package.
  `LFQA_20_controls_overlay.png` present (controls overlay shot).
- Image-tool vision review of the packaged set was unavailable at the time (vision model returned
  no-support); the pixel probes above are the visual evidence for this package — a vision review
  of the packaged shots with the new art is owed.

## Not done in this cycle

- Soak test on the new package.
- Soak test on the new package not re-run.
- `RELEASE_CHECKLIST.md` / `CURRENT_STATUS.md` packaged-version references (exe 02:22:39) were not
  bulk-rewritten; they should be refreshed together with the next evidence pass.
