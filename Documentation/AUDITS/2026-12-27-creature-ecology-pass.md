# 2026-12-27 (late) — Creature ecology pass: creatures now actually move, hunt and respawn

## Two defects found by instrumentation

1. **Creatures never moved at all.** `ALFCreature` is spawned without a controller, and
   `UCharacterMovementComponent::PerformMovement` aborts simulation when the owner has no
   controller unless `bRunPhysicsWithNoController` is set (engine
   `CharacterMovementComponent.cpp` lines 5563 / 5587 / 5800). Nothing in the game set that flag.
   Symptom in the first instrumented run: `LFPredator ... Idle -> Chase` at startup and the
   predator stayed in Chase for the whole 70 s run without ever closing on a target - the state
   machine computed targets that were never executed. Fix: set
   `Movement->bRunPhysicsWithNoController = true` in the constructor.
2. **Wildlife only reacted to the host.** `DecideState` used `GetFirstPlayerController()`, which
   on a listen server is always the host's controller — remote clients were invisible to
   creatures. Replaced with `FindNearestPlayerPawn()` iterating every PlayerController and
   picking the nearest pawn. After the fix the transition log shows the client pawn
   (`LivingFrontierCharacter_...2097`) as nearest player (`... Flee -> Idle (nearest player ...2097)`).

## Ecology added while fixing the above (LFAI module only)

- **Predator hunts grazers** when no player is within its sense radius: finds the nearest living
  grazer within `PreySenseRadiusCm` (6000 cm — predator spawns at radius 7500-9000 and the
  nearest grazer is ~3481 cm away, so the first 2200 cm value never found prey), chases it at
  `ChaseSpeed` and lunges within 170 cm.
- **Predation outcome**: `ALFCreature::HandlePredated()` hides the grazer, disables its movement
  and collision, schedules a respawn after 45 s at its `HomeLocation` (`RespawnAfterPredation`),
  and logs both events. Grazer population stays at 4.
- **Grazers flee predators**: `FindNearestPredator(PreyFleeRadiusCm = 900)` takes priority over
  a player within `SenseRadiusCm`.
- **State-transition logging** (`LF Ecology: <actor> <from> -> <to> (nearest player <pawn>)`)
  — the only observable evidence for AI behaviour in a headless harness run.

## Evidence (final code, 2-client harness, 70 s)

`Documentation/AUDITS/2026-12-27-creature-ecology7.md` — **Verdict: all checks passed.**

Log lines from that passing run:

```
LFGrazer spawned at X=4017.337 Y=-2666.626 Z=125.000   (x4 grazers)
LFPredator spawned at X=7498.414 Y=-2695.532 Z=125.000
LF Ecology: LFPredator_2147482156 Idle -> Chase (nearest player LivingFrontierCharacter_2147482359)
LF Ecology: LFGrazer_2147482161 Wander -> Flee (nearest player LivingFrontierCharacter_2147482359)
LF Ecology: LFGrazer_2147482161 was caught by a predator at V(X=-4159.23, Y=1846.71, Z=72.15); respawning in 45s.
LF Ecology: LFGrazer_2147482161 respawned at V(X=4017.34, Y=-2666.63, Z=125.00) after predation.
LF Ecology: LFGrazer_2147482161 Idle -> Wander (nearest player LivingFrontierCharacter_2147482097)
```

13 ecology log lines in that run: chase → flee → predation → respawn, and nearest-player
switching from the host pawn to a client pawn. Editor + Game targets build green.

## Harness flakiness observed while testing (not caused by the ecology code)

Between 23:55 and 00:10 the two client processes took 40-86 s just to reach "Join succeeded"
(client logs stopped in startup Config lines when killed), so several runs failed the
join/replication gates or timed out mid-probe-chain. This matches the existing intermittent
probe flakes (KI-027). The final run (after the concurrent cook finished) passed all gates.
The TargetPoint spawn fallback was exercised successfully during one of those runs:
`LF spawn: PlayerStart at V(Z=250.00) was occupied; using a free spawn point at V(X=-200.00,
Y=-0.00, Z=250.00)` → pawn spawned at (-200, 0, 250).

## Limits / not claimed

- Behaviour is proven by log lines, not by watching the creatures (headless, no image input).
- No sleeping / feeding / pack / reproduction / day-night reactions yet — only chase-flee and
  predation with respawn.
- No automatic harness gate asserts the ecology log lines; the evidence is the run log file.
- The predator also targets remote clients now, so a predator can lunge at a probe pawn during
  tests (not observed to cause failures in the final run, but it is a possible future flake).
