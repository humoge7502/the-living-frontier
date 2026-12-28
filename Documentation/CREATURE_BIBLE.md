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
- Four states: **Idle**, **Wander**, **Flee**, **Chase** (`ECreatureState`); `DecideState` runs on a decision
  timer, `SteerToward` moves toward the current target at the state's speed.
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
  radius; otherwise wanders/idles around home. If caught by a predator it is hidden and its movement stopped
  (`HandlePredated`), then it respawns at its home point after **45 s** (`PredationRespawnSeconds`).
- **Predator**: looks for prey within 6000 cm, chases and lunges; also chases a player within its sense radius.
  A lunge that connects deals 12 damage. It returns to wander when the chase times out.
- Both species log state transitions for QA; the ecology was observed in harness runs (predator hunts grazer,
  grazer flees; predator attacks only server-side).

## Not implemented / planned

- No neutral wildlife, rare creatures, territorial behaviour, pack/herd group AI, reproduction, dynamic spawning,
  creature progression or environmental (weather/time) responses.
- No creature sounds, vocalisations, locomotion or attack animation.
- No Behaviour Trees/Utility AI yet — the current implementation is a lightweight tick-driven state machine
  (intentionally cheap for server performance); BT/StateTree can replace it per species without changing the
  replication contract.
- Visuals/art are placeholders until the art pipeline delivers authored meshes (see ART_BIBLE.md).

## Acceptance criteria for content expansion

1. New species subclass `ALFCreature` with tuned speeds/radii and an authored mesh; no per-species tick loop.
2. Each behaviour has an observable state log line and a harness/standalone log proof.
3. Server performance measured with the new species counts before adding population.
4. Animation and sound hook points exist before claiming creature presentation is complete.
