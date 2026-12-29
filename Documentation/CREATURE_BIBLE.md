# CREATURE BIBLE — THE LIVING FRONTIER

Status: reflects the C++ `LFAI` module as of 2026-12-28. The behaviour loop is real and server-owned;
the species meshes are authored assets loaded by path but animation, sound, group/reproduction and
environmental responses are **not implemented**.

## Design role

The Landing Basin slice ships one prey species and one predator:

| Species | Class | Role | Spawns |
|---|---|---|---|
| Grazer | `ALFGrazer` | Passive herd animal that flees danger; food/prey for the predator. | 4, placed 2500–7000 cm from the basin centre (seed 1337). Labels `LF_Grazer_%02d`. |
| Predator | `ALFPredator` | Solitary hunter: chases players and grazers, lunges for damage. | 1, placed 7500–9000 cm out. Label `LF_Predator_00`. |

Both derive from `ALFCreature` (`ACharacter`) in `Game/Source/LFAI`. Species meshes come from
`SpeciesMeshPath` (`/Game/Art/Meshes/SM_Grazer`, `/Game/Art/Meshes/SM_Predator`); the base class loads the
mesh at BeginPlay and keeps the primitive body if the asset is missing. Head is a separate mesh slot
(`HeadMesh`, placeholder on the Phase 1 body).

## Shared behaviour model

- Server-authoritative: the server tick runs the behaviour loop; movement replicates to clients; clients never
  simulate AI. Logs: `LFAI` category, e.g. `LF Ecology: <creature> <state> -> <state> (nearest player ...)`.
- Seven states: **Idle**, **Wander**, **Flee**, **Chase**, **Feed**, **Sleep**, **Regroup** (`ECreatureState`); `DecideState`
  runs on a decision timer, `SteerToward` moves toward the current target at the state's speed. `EnterState`
  resets the state timer only on a real transition and rolls the dwell time for Feed/Sleep; `Regroup` lasts
  `RegroupSeconds`.
- Home leash: `HomeRadiusCm = 3000` around the spawn point for wandering.
- Menu safety: a player who is still in the front-end main menu is not a valid target — wildlife cannot wound or
  kill a player while they are signing in/choosing a pilot.

## Species tuning

| Property | Grazer | Predator |
|---|---|---|
| `bIsPredator` | false | true |
| Wander speed | 170 cm/s | 250 cm/s |
| Flee / chase speed | 540 cm/s flee | 640 cm/s chase |
| Sense / fear radius | 650 cm | 1150 cm |
| Prey sense radius | — | 6000 cm (looks for grazers) |
| Prey flee radius | 900 cm (senses predators) | — |
| Attack | none | Lunge: 12 damage to the player (`TakeDamage(12)`); server-only, cooldown `LungeCooldown` |
| Mesh path | `SM_Grazer` | `SM_Predator` |

## Ecology loop

- **Grazer**: flees the nearest predator within its prey-flee radius first, then a player inside its sense
  radius; otherwise it patrols: `Idle -> Wander -> Feed -> Sleep -> Wander ...`. It stops at a grazing spot
  (target reached, or a wander leg longer than `MaxWanderSeconds`) and eats for `FeedSeconds` ±25%, then rests
  for `SleepSeconds` ±25%. If caught by a predator it is hidden and its movement stopped (`HandlePredated`),
  then it respawns at its home point after **45 s** (`PredationRespawnSeconds`).
- **Predator**: looks for prey within 6000 cm, chases and lunges; also chases a player within its sense radius.
  A lunge that connects deals 12 damage. After a kill it turns to the carcass and enters `Feed` before moving
  on; with nothing to hunt it completes a patrol leg and enters `Sleep`. A player inside its sense radius wakes
  a sleeping predator, which switches straight to `Chase`.
- **Herd alarm (grazers)**: the first grazer that sees a direct threat (predator within `PreyFleeRadiusCm` or
  player within `SenseRadiusCm`) records the threat location and alarms every other living grazer within
  `HerdAlarmRadiusCm` (1400 cm). Alarmed grazers flee from the reported location for `HerdAlarmSeconds` (4 s)
  even when the threat is outside their own sense radius (`LF Ecology: <name> alerted by herd to threat at ...`).
  The four basin grazers spawn as a cluster around a shared herd centre (deterministic seed stream) so the
  alarm reaches herd-mates. Verified 2026-12-28: a standalone headless server logged one herd alert followed
  0.4 s later by the alerted grazer's `Wander -> Flee` (see `AUDITS/2026-12-28-herd-alarm.md`).
- **Herd regroup (grazers)**: when a flee ends (`Flee -> Regroup`), a grazer with a living herd-mate within
  `RegroupRadiusCm` (2600 cm) walks toward the nearest one at `WanderSpeed` until it is within
  `RegroupArriveRadiusCm` (450 cm, horizontal) or `RegroupSeconds` (6 s) elapse, then resumes `Wander`
  (`Regroup -> Wander`). Without a herd-mate nearby it goes straight to `Wander` as before. A new threat
  interrupts a regroup (`Regroup -> Flee`). Verified 2026-12-29: standalone log `.git/r111_regroup.log` had
  8 `Flee -> Regroup`, 6 `Regroup -> Wander`, 2 `Regroup -> Flee` and 6 herd alerts; a 2-client 100 s harness
  run passed 26/26 with authority 17/0 (`.git/harness_r111.md`).
- Both species log state transitions for QA (`LF Ecology: <creature> <From> -> <To> (nearest player ...)`).
  Verified 2026-12-28: a standalone headless server produced 14 Feed/Sleep transitions in ~75 s (including
  `Chase -> Feed` after a real kill) and a 2-client 100 s harness run produced 49 transitions with all 26
  gates passing (see `AUDITS/2026-12-28-creature-feed-sleep-cycle.md`).

## Not implemented / planned

- No neutral wildlife, rare creatures, territorial behaviour, flocking/formation steering or boids cohesion
  (herd alarm propagation and a nearest-mate `Regroup` walk-back after a flee exist; there is no herd-centroid
  or formation steering), reproduction, dynamic spawning,
  creature progression or environmental (weather/time) responses. Feeding and sleeping are activity-driven, not
  day-night or weather driven; the states are server-only and not yet replicated for animation.
- Creature voices: two synthesized, replicated voice events exist (grazer flee call `S_GrazerCall`, predator chase growl `S_PredatorGrowl`; `ALFCreature::Vocalize` / `OnRep_VoiceSerial`, T-158); no Idle/Feed/Sleep/Regroup calls. No locomotion or attack animation.
- No Behaviour Trees/Utility AI yet — the current implementation is a lightweight tick-driven state machine
  (intentionally cheap for server performance); BT/StateTree can replace it per species without changing the
  replication contract.
- Visuals/art are placeholders until the art pipeline delivers authored meshes (see ART_BIBLE.md).

## Acceptance criteria for content expansion

1. New species subclass `ALFCreature` with tuned speeds/radii and an authored mesh; no per-species tick loop.
2. Each behaviour has an observable state log line and a harness/standalone log proof.
3. Server performance measured with the new species counts before adding population.
4. Animation and sound hook points exist before claiming creature presentation is complete.
