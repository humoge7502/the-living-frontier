# 2026-12-28 - Harness event gates deterministic: -lfautotest ignores a persisted world-event schedule (T-079)

## Symptom

Round 88's two-client harness run (`.git/harness_r88.md`, client count 2, 100 s) ended **25/26**:

```
[FAIL] World event chat announcement: no FRONTIER world-event line found in the chat relay log
```

The other agent's T-076 gate expects the server log to contain
`LF Chat: [SYSTEM] (Aether Bloom|Salvage Rush) (has begun|is underway)` - an announcement emitted by
`ALFWorldEventDirector` when an event begins or a persisted running event is restored.

## Cause

T-073 now persists the world-event schedule (`worldEvent`: kind / remaining / nextIn /
nextIsSalvage) in the world document and restores it on load. The harness runs with `-lfautotest`
and no `-lfevent*` overrides, so the restored schedule was used: the previous run had left
`kind none, nextIn 148 s`, so no event started inside the 100 s harness window and no
announcement was logged. The other agent's T-076 r2 run at 17:22 passed only because the stored
state at that moment had an imminent/active event (`is underway`). An event-related gate whose
outcome depends on what the previous test run left in the world document is a flaky gate.

## Fix (`6ca9627`, `ALFWorldEventDirector::BeginPlay`)

- `-lfautotest` now also sets `bTestOverride = true` (after the explicit `-lfeventdelay` /
  `-lfeventinterval` / `-lfeventstart` parsing). `RestorePersistentState` therefore logs
  `LF WorldEvent: stored schedule ignored because a -lfevent* test override is active.` and
  returns; `NextBloomInSeconds = FirstBloomDelaySeconds` (45 s by default) gives every harness run
  the same schedule regardless of the world document. Explicit `-lfevent*` hooks still override
  the delay/interval/start type. Normal (non-`-lfautotest`) sessions still restore the persisted
  schedule exactly as before.
- Note: the log text still says "-lfevent* test override" although `-lfautotest` now also
  triggers it (left as-is to avoid wording churn; the behaviour is documented here).

## Verification (executed)

- Editor target: `Result: Succeeded` (3.79 s); Game target: `Result: Succeeded` (19.75 s);
  game exe 17:39:25.
- Two-client harness, 100 s (`.git/harness_r89.md`): **26 of 26 gates PASS** - including
  `World event chat announcement: world event announced in the chat relay as FRONTIER`.
- Server log (`Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`):
  ```
  LF Chat: restored 8 archived line(s) from the chat archive (seq 10).
  LF WorldEvent: stored schedule ignored because a -lfevent* test override is active.
  ...
  LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.
  LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s.
  ...
  LF WorldEvent: Aether Bloom ended - ferrite yield back to x1.
  LF Chat: [SYSTEM] Aether Bloom has ended - ferrite yield is back to normal.
  ```
  (Bloom began at 12:11:05.718, 45 s after the session start; ended at 12:11:50.095.)
- Archive health in that run: 0 `LF Chat: archive append failed`, 0 `archive offline`, 1 restore.
- Chat archive restore also re-observed: 8 archived lines restored at start (seq 10) - the chat
  archive (T-077) and the event announcements (T-076) work together in the same run.

## Limits / consequences

- Under `-lfautotest` the persisted event snapshot is now **never** restored: packaged/headless
  `-lfautotest` runs no longer show "restored Aether Bloom/Salvage Rush" (the T-073 in-game restore
  check was done before this change with a second `-lfautotest` session; that exact invocation
  would now ignore the snapshot). A future in-game restore check should use a plain standalone
  session - `-lfquitafter` now works outside `-lfautotest`, so one can be run without a harness -
  or add an explicit test flag. The backend contract and persistence code are unchanged and the
  restore path was verified in T-073.
- Harness runs still save event transitions to the world document (Begin/End request a save), so
  a normal session launched after a harness run may restore the test-time event state; this is
  dev-test-world contamination only and is ignored by every `-lfautotest` run.
- The gate wording in the server log still names only `-lfevent*`.
