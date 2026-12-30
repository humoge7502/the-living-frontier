# 2026-12-30 - KI-047 fix: bounded retry for the host dev-bridge auth failure (T-216)

## Why

KI-047 (T-215): both packaged 2-client harness runs on the T-214 package (exe 17:08:54) failed
(21/27, then 22/27) because the listen-server host's first Nakama sign-in failed at startup
with `Nakama auth failed: socket error:` -> `Persistence offline for char_Krishna-81EB8CE19089`.
`ULFPersistenceComponent::HandleAuthResult` set `State = Failed` and returned with no retry, so
the host stayed offline for the whole session. The trade-accept / trade-cancel wire probes
then had no funded "other" player (host ineligible) and drained the second client's single
credit, failing at accept (run 1) or cancel (run 2).

## What changed

- `Game/Source/LFGameplay/Public/LFPersistenceComponent.h`: new
  `int32 AuthRetryAttempts = 0;` (next to `IdentityAttempts`).
- `Game/Source/LFGameplay/Private/LFPersistenceComponent.cpp`, `HandleAuthResult`:
  - On failure, for the **dev-bridge path only** (`!bUsingAccountSession`) while
    `AuthRetryAttempts < 6`: increment, disconnect and null the Nakama client (fresh connect on
    the retry), set `State = Connecting`, status `auth retry N/6 (<error>)`, log
    `Persistence auth failed for <id> (<error>); retry N/6 in 2 s.` and re-arm
    `IdentityRetryTimer` for `ConnectAndLoad` after 2 s; return.
  - On success: `AuthRetryAttempts = 0`.
  - After 6 failed retries: `State = Failed` as before, log
    `Persistence offline for <id> after N auth retries: <error>`.
  - The account-session path (`AuthenticateWithSession` with a real token) is **not** retried
    (unchanged behaviour).
- `ApplyAccountSessionChange` and `OnAccountSessionCleared` (the account-switch resets) also
  reset `AuthRetryAttempts = 0`.

Retry budget: 6 attempts, 2 s apart (~12 s after the first failure) - enough for a transient
startup socket error, bounded so a genuinely offline backend still settles on Failed.

## Verification (executed 2026-12-30)

- **Build**: `build.ps1 -Target Both` -> Editor **OK** (198.81 s), Game **OK** (60.07 s), exe
  **19:16:48**, exit 0 (no compile/link errors).
- **2-client dev harness** on exe 19:16:48 (`.git/harness_r134.md`): **27 PASS / 0 FAIL**
  (authority 19/0, all wires and panel probes PASS), **0** `Fatal error` / `Ensure condition` in
  server, client1 and client2 logs. The host's persistence loaded normally in this run
  (`Persistence ready for char_Krishna-81EB8CE19089 (loaded seq 695)`, then two clients ready),
  i.e. **no auth failure occurred, so the retry branch was not exercised here**.
- **Not yet verified**: a run where the first auth actually fails (the KI-047 scenario) - to be
  exercised by the next packaged 2-client harness run once a package is built with this exe.
  The packaged `Dist\Windows` (exe 17:08:54) predates this fix. The other agent was mid-edit on
  several widget files (19:09-19:19 local) at build/package time, so the package refresh is
  deferred until their WIP settles.

## Limits / notes

- Fix covers the dev-bridge (guest) auth path used by the listen-server host and dev clients.
  Real account sessions still fail fast by design.
- No automated test covers the retry timing (it depends on a transient backend/connect error);
  evidence for the fix will be the log line `retry N/6` followed by
  `Persistence ready for ...` in a failing-auth run, plus the packaged harness gates.
- 6 x 2 s retry window is a judgement call; a backend that is down for longer still marks the
  host Failed for the session (same as before).
