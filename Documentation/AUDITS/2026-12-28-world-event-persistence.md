# 2026-12-28 - Persisted world-event schedule with restart recovery (T-073)

## Why

Both dynamic world events (Aether Bloom = ferrite yield x2, Salvage Rush = harvest credits x2)
lived only in `ALFWorldEventDirector` timers: every server restart reset the cycle, so a Bloom
running at shutdown vanished and a restart always waited the 45 s first-delay again. Phase 11
requires "persistence where required, recovery after server restart".

## Wire contract (world document)

`lf_save_world` / `lf_load_world` now carry an optional `worldEvent` object in the same document
as structures and settlements:

```
worldEvent: { kind: 'none' | 'bloom' | 'salvage', remaining: 0..3600, nextIn: 0..86400, nextIsSalvage: bool }
```

- Absent field (older documents) → default `{ kind:'none', remaining:0, nextIn:0, nextIsSalvage:false }`.
- `remaining` = seconds left of a running event; `nextIn` = seconds until the next event while none
  runs; `nextIsSalvage` = which event comes next (the two alternate).
- Validation errors: `invalid_world_event`, `invalid_world_event_kind`,
  `invalid_world_event_remaining`, `invalid_world_event_next_in`,
  `invalid_world_event_next_is_salvage`. Only the world-server account may write (unchanged ACL).

## Game implementation

- **`ALFWorldEventDirector`** (`Public|Private/LFWorldEventDirector.*`):
  - snapshot API: `GetPersistentKind()` (`bloom`/`salvage`/`none`), `GetPersistentRemaining()`,
    `GetPersistentNextIn()`, `IsNextEventSalvage()`;
  - `RestorePersistentState(Kind, Remaining, NextIn, bNextIsSalvage)` - server-only; a running
    Bloom/Salvage resumes with the clamped remaining time (max = event duration), otherwise the
    idle countdown and next type continue from the saved values;
  - `BeginBloom/BeginSalvage/EndBloom/EndSalvage` request a debounced world save so transitions are
    persisted;
  - when any `-lfeventdelay` / `-lfeventinterval` / `-lfeventstart` test override is present the
    stored schedule is **ignored** (logged as `stored schedule ignored because a -lfevent* test
    override is active`) so the verification hooks stay deterministic.
- **`ALFSettlementRegistry`**: `SaveWorld` adds the `worldEvent` object from
  `ALFWorldEventDirector::Find(World)` to the payload; `HandleWorldLoaded` reads it (alongside
  `seq`) and calls `RestorePersistentState` before the settlements/structures are restored. Both
  directions are no-ops when no director exists.
- **Backend** (`Backend/nakama/index.js`): `validateWorld` validates/normalises `worldEvent`,
  `saveWorld` stores it, `loadWorld` returns it (default on absent).
- **Tests**: new `Tests/Integration/nakama_world_event_smoke.mjs` (15 checks) added to
  `Tests/run_backend_suites.mjs` under `--world` **after** the world smoke (both rewrite the world
  document; world smoke asserts the document starts absent).

## Evidence (executed)

- Backend on a **fresh isolated compose stack** (`lfci`, alternate ports, new volume; torn down
  after): `nakama_world_smoke.mjs` **25/25 PASS**, then `nakama_world_event_smoke.mjs` **15/15
  PASS**: default none on a fresh world; Bloom snapshot round-trip (30 s, nextIsSalvage true);
  Salvage snapshot with fractional remaining (12.5); idle schedule (nextIn 77, nextIsSalvage true);
  unknown kind, remaining > 3600, nextIn > 86400, non-boolean nextIsSalvage and non-object
  worldEvent all refused with the stored document unchanged (seq 7 -> 7); save without
  `worldEvent` accepted and stored as `none`; partial fields default (nextIn 0, nextIsSalvage
  false); unauthenticated HTTP RPC 401. In the same fresh-stack runner the other suites also
  passed: persistence 21, economy 18, trade 43, characters 22, missions 11, authorization 8.
- Editor and Game targets built green (`Result: Succeeded`; game exe 16:49:12).
- **In-game persist:** dev session 1, `-lfautotest -nullrhi -lfeventdelay=2` (log
  `.git/world_event_persist1.log`):
  ```
  LF WorldEvent: first bloom delay overridden to 2.0s by the command line.
  LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.
  LF WorldEvent: stored schedule ignored because a -lfevent* test override is active.
  LF World: saved 0 structure(s), 1 settlement(s).
  ```
  Postgres `lf_world` then: seq **1542**, `worldEvent = {"kind":"bloom","remaining":42.899654...,
  "nextIn":0,"nextIsSalvage":false}` (remaining captured at the debounced save, ~2 s after start).
- **In-game restore:** dev session 2 with **no** event flags (log
  `.git/world_event_persist2.log`):
  ```
  LF WorldEvent: restored Aether Bloom with 43s remaining.
  LF World: restored 0 structure(s) and 2 settlement(s) from the world document (seq 1542).
  ```
  The event resumed from the stored document instead of starting a new 45 s countdown.

## Limits / notes

- The saved `remaining` is a snapshot at save time (transitions trigger a debounced save ~2 s
  later, and any structure save also captures it), not a continuously updated clock. A hard kill
  mid-event therefore restores the event near the beginning of its window, not at the exact
  elapsed position; a graceful EndPlay flushes only a pending debounce (no forced save on
  shutdown). The schedule type/order and the idle countdown are exact.
- Only the Aether Bloom restore was exercised in-game; the Salvage Rush path is symmetric code and
  was verified at the backend contract level (round-trip of kind `salvage`), not by a second
  in-game restore run.
- Test overrides (`-lfevent*`) deliberately suppress restore - a harness or event verification run
  does not reflect persisted state.
- World-document writes from event transitions bump the world seq like any other save.
- Side effect while validating: a `nakama_world_smoke.mjs` run was accidentally executed once
  against the shared dev stack instead of a fresh one, which rewrote the dev test world document
  (now seq 1542 with the persisted Bloom above; the earlier dev artifacts were test probe
  structures/settlements). The authoritative backend assertions in this audit came from the fresh
  isolated stack. The pre-cleanup backup remains at `.git/world_backup_before_cleanup.json`.
