# 2026-12-28 - Harvest RPC probe aim: trace from the eyes, not the feet (KI-027 family, T-054)

## Symptom

Occasional `LFAutoTest SERVER: RPC PROBE FAILED` with the server log showing the probe pawn
standing at a valid standpoint but `LF ServerInteract ... resolved target 'none'`, e.g.

```
LF ServerInteract: pawn 'LivingFrontierCharacter_2147482092' at V(X=-8991.74, Y=-5392.00, Z=98.15) resolved target 'none'
```

The node was at `V(X=-9161.74, Y=-5392.00, Z=130.00)` - 170 cm away horizontally, 32 cm above the
pawn's feet.

## Cause

`ALivingFrontierCharacter::TraceInteractTarget` traces from `GetActorEyesViewPoint()` (pawn
location + `BaseEyeHeight`, the ACharacter default 64 cm) along the pawn's view direction.
`ALFAutoTestReporter::ArmRpcProbe` and `KeepProbeAimed` computed the aim direction from the
pawn's actor location (the feet), so the ray from the eyes pointed at a spot 64 cm above the node
at the 170 cm probe range and passed over small deposits. Which node the probe picks depends on
the line-of-sight search, so the failure looked intermittent (the earlier KI-033 fix, skipping
depleted nodes that could not be harvested, removed one other source of the same log line).

## Fix (`2c1e350`, `Game/Source/LFGameplay/Private/LFAutoTestReporter.cpp` only)

Both aim sites now call `GetActorEyesViewPoint(AimEyeLocation, AimEyeRotation)` on the pawn and use
`(Node->GetActorLocation() - AimEyeLocation).Rotation()` - the same origin the trace uses.

## Verification

- Editor and Game targets build green.
- Two-client harness run on the binary with the fix (`.git/harness_aimfix2.md`): **all 20 gates
  PASS** - 2/2 clients joined, replication tick 117/117, authority checks 9 passed / 0 failed,
  2/2 refused inventory writes, harvest RPC probe PASS, demolish probe PASS, trade (offer /
  accept / reload + cancel wire), chat, sprint, settings, menu, inventory, map and crafting panel
  probes PASS.
- First run with the fix (`.git/harness_aimfix.md`): harvest probe passed, but the run then failed
  at the *trade cancel wire probe* ("the offer went to 'Krishna-F35A515E41B2', not the armed client
  'Krishna-8573A5BF4DE9'"), which chained chat and sprint probes to FAIL. The next run passed every
  gate, so that was a separate probe-order flake in the concurrent agent's trade-cancel test, not
  the aim change. It should be looked at separately.
- Log detail from the first run: shot 1 at 07:18:13.801 still resolved `'none'`, shot 2 at
  07:18:15.280 resolved `LFResourceNode_2147482194` and the server recorded the harvest
  (`1 -> 2`).

## Residual limit

The first shot can still miss when the owning client's movement update (`ServerMove`) overwrites
the server-side control rotation between `KeepProbeAimed` and processing `ServerInteract`; the
trace then uses the client's own view rotation instead of the probe aim. The probe fires 4 shots
1.5 s apart, so one miss is tolerated (observed above: miss then hit on shot 2). A strictly
deterministic fix would replicate the aim target to the client's reporter and have the aiming
client rotate its own controller toward it; that was not done in this change.
