# 2026-12-29 - Grazer herd regroup (herd cohesion after a flee)

## Why

T-096 gave grazers herd alarm propagation, but the CREATURE_BIBLE recorded the gap explicitly:
"fleeing grazers move independently and do not regroup". An alarm makes the herd scatter; once
the threat is gone every grazer simply resumed its own wander leg, so the cluster that had been
spawned together drifted apart for good. This adds the missing return step: after a flee ends,
a grazer with a living herd-mate within reach walks back toward it (a `Regroup` state) before
it resumes grazing/resting.

## What changed (`Game/Source/LFAI`)

`ALFCreature`:

- `ECreatureState` gained **`Regroup`** (grazer only; the predator branch never enters it).
- New tunables (`UPROPERTY(EditDefaultsOnly, Category="LF|Creature")`):
  `RegroupRadiusCm = 2600` (search radius for a herd-mate), `RegroupSeconds = 6` (max time
  spent walking back), `RegroupArriveRadiusCm = 450` (horizontal distance counted as rejoined).
- New helper `ALFGrazer* FindHerdMate(float MaxDist) const` - nearest other, non-predated
  grazer within `MaxDist` (all `ALFGrazer` actors are grazers, so no species flag needed).
- **Flee end** (grazer branch): when the threat is gone and `State == Flee`, the grazer now
  enters `Regroup` toward a herd-mate if `FindHerdMate(RegroupRadiusCm)` finds one, else it goes
  to `Wander` with a random home point as before.
- **Regroup tick**: each decision, if the mate is gone, or the 2D distance to it is within
  `RegroupArriveRadiusCm`, or `StateTimer >= StateDuration` (the 6 s cap), the grazer switches to
  `Wander` with a random home point; otherwise `MoveTarget` follows the mate's current location.
  `EnterState(Regroup)` sets `StateDuration = RegroupSeconds`; the decision-timer steering branch
  includes `Regroup` at `WanderSpeed`.
- Threat checks still come first, so a predator/player (or a fresh herd alarm) interrupts a
  Regroup with `Flee`; a sleeping/feeding grazer is unaffected.
- `StateName(Regroup)` returns `"Regroup"`, so the existing `LF Ecology: <actor> <From> -> <To>`
  log line records every transition (`Flee -> Regroup`, `Regroup -> Wander`, ...`).

## Verification (executed 2026-12-29)

1. **Build**: Editor `Result: Succeeded` 55.73 s; the Game link first failed `LNK1104` because
   the concurrent agent's build locked `LivingFrontier.exe`; the retry after processes cleared
   succeeded (13.05 s, exe **08:13:07**).
2. **Standalone headless listen server** (`.git/r111_regroup.log`, `-lfautotest
   -lfephemeralidentity`, ~110 s + 28 s after the `[SYSTEM]` event announcement):
   `LF Ecology:.*Regroup` showed **8 `Flee -> Regroup`**, **6 `Regroup -> Wander`** and
   **2 `Regroup -> Flee`** interrupts, with 6 `alerted by herd` events and 10 grazer Flee
   transitions in the same run. Examples:
   `LFGrazer_2147482154 Flee -> Regroup`, `LFGrazer_2147482153 Regroup -> Wander`,
   `LFGrazer_2147482154 Regroup -> Flee`. No `Error:`/`Fatal`/ensure lines.
3. **2-client 100 s harness** (`.git/harness_r111.md`, exe 08:13:07): **26 gates PASS / 0 FAIL**,
   `Server authority checks: 17 passed, 0 failed` (includes the other agent's beacon/vendor/HUD
   work up to T-120; T-123/T-124 were docs-only commits after the exe was built).

## Limits / notes

- Regroup is a single-target steering toward the nearest herd-mate, not full flocking/formation
  or boids cohesion; the herd anchor is the nearest living grazer (not the herd centroid).
- The 6 s cap and 2600 cm search radius mean a widely scattered herd is not searched for; the
  abrupt timeout/arrival switches straight to a random wander point.
- No animation or sound hooks for Regroup; states remain server-only and movement replicates.
- No automated unit test for the new state; evidence is the runtime transition logs + harness
  regression, as for the earlier Feed/Sleep states.
