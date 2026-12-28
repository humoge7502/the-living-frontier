# 2026-12-28 — World save flush on graceful shutdown (`EndPlay`) + test hook `-lfquitafter`

## The gap

KI-020 residual: "a structure placed in the last ~2 s before a kill is still lost (no
save-on-shutdown)". A clean exit (closing the window, Quit to desktop) also lost a world change
that was still sitting in the 2 s debounce — the debounced `SaveWorld` never ran because the
world was torn down first. The character persistence component already had an `EndPlay` flush; the
settlement registry had no `EndPlay` at all.

## The change

- `ALFSettlementRegistry` gained `virtual void EndPlay(const EEndPlayReason::Type) override`:
  when the server is authority, the world is loaded, the Nakama client exists and a debounced save
  is pending (`IsTimerActive(SaveDebounceTimer)`) or a pre-load save request is queued, it calls
  `SaveWorld()` immediately and logs
  `LF World: EndPlay flush of a pending world save.` (best effort: the RPC is asynchronous, and a
  hard kill still cannot be caught — that is what the debounce is for).
- Test hook `-lfquitafter=<seconds>` in `ALivingFrontierGameMode::BeginPlay`: a timer calls
  `FPlatformMisc::RequestExit(false)` (graceful) after N seconds, so the shutdown path can be
  exercised headlessly. It logs `LF test hook: graceful exit requested by -lfquitafter.`

## Evidence (`shutdown_test.log`)

Headless listen server, `LandingBasin?Listen -port=7777 -lfautotest -lfquitafter=9 -log -nullrhi …`;
the self-check builds at ~8 s, the debounce runs to ~10 s, the graceful exit request lands at ~9 s:

```
04:31:43.142  LFAutoTest SERVER: authority check 7 pass - build succeeded, 8 FerriteShard charged, structure 'LFStructure_2147482115' spawned.
04:31:44.140  LF test hook: graceful exit requested by -lfquitafter.
04:31:44.140  LogWindows: FPlatformMisc::RequestExit(0, ...)
04:31:44.143  LF World: EndPlay flush of a pending world save.
04:31:44.144  LF World: saved 8 structure(s), 6 settlement(s).
04:31:44.982  LogExit: Preparing to exit.
04:31:45.058  LogExit: Exiting.
```

Process exit code 0. Postgres after the run: `value->>'seq' = 1382`,
`jsonb_array_length(structures) = 8`, `jsonb_array_length(settlements) = 6` — the shutdown save
was accepted by the backend even though the "save accepted" log line did not get to print before
the process exited (the RPC goes out during EndPlay; its callback does not run).

## Limits / not claimed

- Best effort only: a hard kill (`Stop-Process -Force`, crash) still loses the debounce window;
  the harness and restart test kill hard by design.
- The "save accepted by backend" callback was not observed in the shutdown log (process exited
  first); backend acceptance is inferred from the DB row (seq 1382, 8 structures, 6 settlements).
- No repeated runs / soak test of the shutdown flush; one controlled run.
- The `-lfquitafter` hook is a test aid and is inert without the command-line flag.
