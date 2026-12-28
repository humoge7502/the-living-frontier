# 2026-12-28 — Dynamic world event: "Aether Bloom" (x2 Ferrite yield window) — T-045

## What was added

- `ALFWorldEventDirector` (`Game/Source/LFGameplay/Private/LFWorldEventDirector.cpp`, `.h`):
  - A single replicated actor spawned by `ALivingFrontierGameMode::BeginPlay` on the server.
  - Cycle: first bloom 45 s after the session starts, lasts 45 s, repeats every 150 s
    (`FirstBloomDelaySeconds`, `BloomDurationSeconds`, `NextBloomIntervalSeconds`).
  - `bBloomActive` is replicated (`ReplicatedUsing = OnRep_Bloom`; `bAlwaysRelevant`) so every
    client sees the event; the timers run on the server only. `OnRep_Bloom` logs what the client sees.
  - `IsBloomActive()` / `GetBloomRemaining()` / static `Find(WorldContext)`.
  - Test hook: `-lfeventdelay=<seconds>` overrides the first delay so a self-test's harvest falls
    inside the window.
- `ALFResourceNode::Harvest` (server path): while the bloom is on, a FerriteShard harvest yields
  `YieldPerHarvest * 2` and logs `LF WorldEvent: Aether Bloom doubled the ferrite yield at <node> to 2.`
  (same authority gate as the inventory mutation, so a client cannot influence it).
- `ULFGameHUDWidget`: new `WorldEventText` line under the stats — shows
  `WORLD EVENT: Aether Bloom - Ferrite yield x2` while the replicated flag is on, empty otherwise.
- Log lines: `LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.` /
  `... ended - ferrite yield back to x1.` / `client sees Aether Bloom = active|ended`.

## Verification

1. Headless 100 s `-lfautotest` server (`worldevent_test2.log`): the event fired on schedule —
   `LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.` at 04:12:35 and
   `... ended - ferrite yield back to x1.` at 04:13:11; the tick loop ran to 119.
2. Doubled-yield path (`worldevent_test3.log`, `-lfeventdelay=3` so the bloom covers the self-check
   harvest at ~8 s):
   ```
   LF WorldEvent: first bloom delay overridden to 3.0s by the command line.
   LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.
   LF WorldEvent: Aether Bloom doubled the ferrite yield at LFResourceNode_2147482195 to 2.
   LFAutoTest SERVER: authority check 2 pass - in-range harvest accepted, inventory 4 -> 6.
   LFAutoTest SERVER: authority self-check complete - 7 passed, 0 failed.
   ```
   (Without the bloom the same check reports `4 -> 5` — so the multiplier is visible in the
   authoritative inventory delta.)
3. 2-client harness 100 s with the event in the build: **Verdict: all checks passed** (19 gates),
   `Documentation/AUDITS/2026-12-28-world-event-harness-2client.md`; server log shows
   `Aether Bloom begins ...` at 04:18:48 and `... ended ...` at 04:19:33 during the run.
4. Editor + Game targets build green.

## Limits / not claimed

- Only one event type exists (Ferrite yield x2). Weather, migrations, ecological shifts etc. are not
  implemented.
- The HUD line's text was not visually inspected (headless, no image input); its construction and
  the replicated flag were exercised through the log lines only.
- `-lfeventdelay` is a test hook; the shipping default stays 45 s.
- The event is not persisted (a restart resets the schedule); acceptable for a transient event.
- Server timing used game-time `DeltaSeconds` (with heavy load the measured wall-clock duration was
  ~36 s in one run vs 45 s game time); the server authoritative timer is what counts.
- No automated harness gate asserts the world-event log lines yet; the evidence is the run logs.
