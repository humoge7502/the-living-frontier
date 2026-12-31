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

## Not done in this cycle

- Packaged visual QA (`-lfvisualqa` on the packaged exe) not re-run — the 20-shot set on the dev
  exe from the same content cook is the latest visual evidence (`.git/lfqa_hud10.log` predates the
  art pass; the 19:20 cook changed the art).
- Soak test on the new package not re-run.
- `RELEASE_CHECKLIST.md` / `CURRENT_STATUS.md` packaged-version references (exe 02:22:39) were not
  bulk-rewritten; they should be refreshed together with the next evidence pass.
