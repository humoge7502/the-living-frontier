# 2026-12-30 - Demolish self-check G survives a predator knockback (T-176)

## Symptom (found during the T-173 packaged verification)

In the packaged headless self-check of the fresh candidate (`.git/pkg173_headless.log`, exe
02:08:03) the demolish self-check failed:

```
LF LivingFrontierCharacter_2147482420 took 12 damage from LFPredator_2147482213 (health 108)
...
demolish check E pass - non-owner refused, structure still standing.
demolish check F pass - owner removed the structure.
Warning: LF Demolish: refused pawn 'LivingFrontierCharacter_2147482420' - structure 'struct_552_606_448' is 1137 cm away (max 500).
Error: LFAutoTest SERVER: DEMOLISH CHECK G FAILED - owner could not demolish built structure 'struct_552_606_448' (returned false, actor still valid, ferrite 4 -> 4, expected +4).
demolish self-check complete - 2 passed, 1 failed.
```

The build check had built `struct_552_606_448` beside the pawn ~5 s earlier. The creature AI
attack on the player is a knockback (`ALFCreature`: `LaunchCharacter(Dir * 900.f + Z 420.f)`);
the log shows the predator hit the pawn 1 s before the demolish check, which launched it out of
the 500 cm demolish range gate (2D distance 1137 cm), so the production demolish verb correctly
refused. The same check passed in the previous packaged run (T-166) and in the 2-client harness
runs - it depends on whether a predator happens to hit the pawn in the 5 s window.

## Fix

`LFAutoTestReporter::RunDemolishSelfCheck`, check G branch: before the demolish attempt the owner
pawn is placed back beside the structure it built:
`Pawn->SetActorLocation(Built->GetActorLocation() + FVector(150.f, 0.f, -150.f), false, nullptr,
ETeleportType::TeleportPhysics);` (150 cm to the side, on the build-site ground; the structure
actor sits 150 cm above the site). The check then tests the demolish gate (owner, range, refund)
rather than the pawn's luck with predators. No game code changed; the attack knockback stays.

## Verification (executed 2026-12-30)

- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 79.27 s; Game Succeeded 1081.52 s, exe
  **03:10:40**, exit 0 (the tree included the other agent's T-174 HUD code, committed `1bc5b8e`
  during the build). The exe was then relinked by the other agent at 03:12:13 with their next
  WIP (LFCharacterSheetWidget.cpp); the runs below used 03:12:13 with the same reporter source.
- **Standalone `-lfautotest` headless** on the dev exe (`.git/r126_g.log`): after a predator hit
  the pawn again earlier in the run, `demolish check E pass`, `F pass`, **`G pass - built structure
  'struct_552_606_748' removed by its owner (refund 4 ferrite)`**, `demolish self-check complete -
  3 passed, 0 failed.`
- **2-client harness** (`.git/harness_r126.md`, 100 s): **26/26 gates PASS**, server authority
  **19 passed / 0 failed**; server log `demolish check E/F pass`, `G pass - built structure
  'struct_-132_1091_748' removed by its owner (refund 4 ferrite)`, `demolish self-check complete -
  3 passed, 0 failed.`
- Before the fix the packaged headless run logged `DEMOLISH CHECK G FAILED ... 1137 cm away`;
  after it both the standalone run and the harness pass G.

## Limits / notes

- The packaged candidate at `Dist\Windows` (exe 02:08:03, pak 02:25:28, T-173) still contains the
  pre-fix reporter and its headless self-check recorded demolish 2/1; a package refresh is needed
  to include this fix.
- The fix moves the server's first controller pawn; the checks after it (discovery self-check
  teleports the pawn itself; the trade check puts players beside each other) are unaffected in
  the harness run above.
- No automation test covers the demolish self-check (harness / standalone log evidence only).
- A knockback can still move the pawn during other range-dependent checks; this change only
  stabilises check G.
