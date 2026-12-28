# 2026-12-28 - Grazer herd: clustered spawn and herd alarm propagation (Phase 5 pack behaviour)

## Why

The wildlife had feeding/sleeping (T-094) but grazers were independent: each reacted only to a
threat inside its own 650 cm sense radius, and the four grazers spawned scattered over the
2500-7000 cm band. A herd that never stands together and never warns its members is not pack
behaviour. This adds the first herd mechanic: a grazer that first sees a threat alarms nearby
grazers, which flee from the reported threat location even if it is outside their own sense
radius.

## What changed

**`Game/Source/LFAI/Public/LFCreature.h` / `Private/LFCreature.cpp`** (`ALFCreature`):

- New tunables (grazer path): `HerdAlarmRadiusCm = 1400` (0 disables the alarm) and
  `HerdAlarmSeconds = 4`.
- New private state: `HerdAlarmTimer`, `HerdThreatLocation`.
- New helpers: `ReceiveHerdAlarm(ThreatLocation)` (sets the timer/location on a grazer and logs
  `LF Ecology: <name> alerted by herd to threat at <loc>.`, ignored while already fleeing or
  predated) and `AlarmNearbyGrazers(ThreatLocation)` (iterates live grazers within
  `HerdAlarmRadiusCm`, excluding itself, and returns the number newly alarmed).
- Grazer decision: direct-threat detection is unchanged (predator within `PreyFleeRadiusCm` first,
  then a player within `SenseRadiusCm`), but the flee branch is now taken when `bDirectThreat` OR
  `HerdAlarmTimer > 0`. When a grazer that was not already fleeing sees a direct threat it sets
  its own alarm timer, records the threat location and calls `AlarmNearbyGrazers`. Every fleeing
  grazer steers away from the resolved threat location (direct threat if present, else the
  alarmed location). The timer decrements every tick.
- Server-side simulation only; no new replicated properties; movement still replicates.

**`Game/Source/LFWorld/Private/LFBlockoutGenerator.cpp`**:

- The four grazers now spawn around one `HerdCentre` (`RandomGroundPoint(Stream, 2600, 4200)`)
  with per-grazer offsets of 250-700 cm, still from the deterministic seed stream. They stand
  within the 1400 cm alarm radius instead of being scattered up to ~4500 cm apart, so the alarm
  can actually reach herd-mates; they also graze together. The predator spawn is unchanged in
  shape (one predator, 7500-9000 cm); its exact position shifts because the seeded stream draws
  a different number of values.

## Verification (executed 2026-12-28)

1. **Build** via `Tools/build-tools/build.ps1 -Target Both` after each change:
   - first build (alarm code, scattered spawn): Editor `Result: Succeeded` 37.05 s, Game
     `Result: Succeeded` 31.96 s, exe 21:55:25;
   - second build (clustered spawn): Editor `Result: Succeeded` 17.39 s, Game `Result: Succeeded`
     26.43 s, exe 22:01:39.
2. **Standalone headless listen server before the spawn change** (`.git/r101_herd.log`, ~75 s):
   **0** `alerted by herd` lines (only 2 grazer flees; grazers spawn too far apart for the
   1400 cm alarm). This is why the spawn fix was needed - the first version was real code but
   unverifiable in the world.
3. **Standalone headless listen server after the spawn change** (`.git/r101_herd2.log`, ~90 s):
   **1 herd alarm** -
   `LF Ecology: LFGrazer_2147482156 alerted by herd to threat at V(X=1277.93, Y=-2533.71, Z=72.15).`
   at 16:32:51.517, followed 0.4 s later by `LFGrazer_2147482156 Wander -> Flee` and by
   `LFGrazer_2147482154 Wander -> Flee` in the same frame; the run had 4 grazer Flee transitions,
   2 predations (`was caught by a predator ... respawning in 45s`), 2 `LFPredator Chase -> Feed`
   and 12 Feed/Sleep transitions; authority self-check **12 passed / 0 failed**; no
   `Error:`/`Fatal`/ensure lines.
4. **2-client 100 s harness** (`.git/harness_r101.md`, exe 22:01:39): **25 PASS, 1 FAIL**.
   The one failure is `Client->server demolish RPC` -
   `DEMOLISH PROBE FAILED - probe armed but the structure was not removed`. This is **not** an
   AI change: the other agent's uncommitted WIP at the time rewrote the demolish probe aim in
   `LFAutoTestReporter.cpp` (`DemolishProbeAimPoint` look-at logic) and `LivingFrontierCharacter.*`
   (Beacon build/demolish); both clients fired 20 demolish shots, the server logged
   `demolish probe armed ... probe structure 'demolish_wire_probe'` and the failure line
   `probe structure still standing after a client fired DemolishStructure()`. The same gate had
   passed 26/26 in `.git/harness_r94.md` on the exe before that WIP. All other 25 gates passed,
   including both clients joined, authority 11/0, inventory write refusals, trade/chat/sprint
   wire probes, all panels, HUD scale, mission panel and the world-event chat announcement.

## Limits

- The alarm carries only a threat location for 4 s; it does not carry which actor or whether it
  was a predator or a player, and it is not refreshed while a grazer is already fleeing (a
  herd-mate joining the flee late raises a fresh alarm, but repeated alarms from the same grazer
  are not re-sent).
- No formation/cohesion steering: fleeing grazers move away from the threat independently and
  do not regroup, and sleeping grazers are not woken by an alarm (the alarm branch overrides
  Sleep because the flee condition is checked first, so an alarmed sleeper does flee).
- Alive grazers are found by iterating all `ALFGrazer` each time an alarm is raised; trivial at
  4 grazers, needs a spatial index at population scale.
- The herd is a fixed spawn cluster, not dynamic herding or migration; no reproduction/population
  management.
- 1 alarm in a ~90 s run is evidence that the mechanism works, not a statistical measure of herd
  behaviour. The 26-gate harness regression is currently 25/26 because of the other agent's
  in-flight demolish-probe WIP; re-run after that lands before quoting 26/26.
