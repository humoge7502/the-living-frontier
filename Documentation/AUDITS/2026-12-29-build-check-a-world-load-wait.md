# 2026-12-29 - Build check A waits for the world-document load instead of racing it (KI-036 mitigation)

## Why

KI-036 was found on the first packaged run of 2026-12-29: `RunBuildPersistSelfCheck` is armed on
a fixed 22 s `BuildCheckTimer`, and if `ALFSettlementRegistry::HasLoadedWorld()` is still false
at that instant it counts BUILD CHECK A as failed and returns - skipping build checks B, C, D
entirely. On that run the world document finished loading 0.37 s after the timer (restore at
18:45:00.480 vs the check at 18:45:00.111). The load is asynchronous (Nakama auth + RPC), so a
slow start can always lose this race.

## What changed

**`Game/Source/LFGameplay/Private/LFAutoTestReporter.cpp`** `RunBuildPersistSelfCheck`:

- When `!Registry->HasLoadedWorld()` the check now re-arms `BuildCheckTimer` for **2 s** and
  returns instead of failing, for up to **15 re-arms (30 s extra)** tracked by the new member
  `BuildCheckLoadAttempts` (declared in `LFAutoTestReporter.h`).
- Only after those waits does it still count `BuildChecksFailed` and log
  `BUILD CHECK A FAILED - world document was never loaded after %d wait(s), so no save can be
  trusted.` - so a permanently offline backend still fails honestly, now with the number of
  waits.
- Nothing else changes: once the world is loaded the checks run exactly as before (A pass,
  B unaffordable refusal, C build, D save), and `BuildChecksPassed` still comes from the same
  place.

## Verification (executed 2026-12-29)

1. **Build**: Editor `Result: Succeeded` 91.23 s. The Game link again hit `LNK1104` while the
   concurrent agent held `LivingFrontier.exe`; after processes cleared the retry succeeded
   (`Result: Succeeded`, 20.68 s, exe **08:58:58**).
2. **Standalone headless listen server** (`.git/r112_buildcheck.log`, `-lfautotest
   -lfephemeralidentity`): `LF World: restored 3 structure(s) and 7 settlement(s) ... (seq 1912)`
   at ~8 s; `build check A pass - world document loaded (3 structure(s) restored at boot)`,
   `B pass`, `C pass - structure 'struct_552_606_448' built`, `authority self-check complete -
   17 passed, 0 failed`, `build check D pass - ... (seq 1913 -> 1914)`,
   `build self-check complete - 4 passed, 0 failed (world save seq 1914)`. The normal path is
   unchanged (world loaded well before the 22 s timer, so no retry was needed).

## Limits / notes

- The retry path itself was **not** exercised with a genuinely slow load: forcing Nakama to be
  slow/offline would disrupt the shared dev stack, so KI-036 stays **Open** with the mitigation
  recorded (the failure log now reports the wait count). A future run that sees the world load
  later than 22 s should show check A passing on a retry.
- The 30 s extra window covers a load that is delayed, not a permanently unreachable backend
  (that still fails BUILD CHECK A, by design, after ~52 s from the report start).
- The other agent's in-flight `LFCraftingWidget.cpp` change (vendor hint text) was not staged or
  committed here; only the two reporter files and docs are in this commit.
