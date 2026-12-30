# 2026-12-30 - Packaged T-212 candidate: harness rerun fails 21/27 then 22/27 - host persistence offline after a startup auth socket error (T-215, KI-047)

## What was tested

The T-214 package (`Dist\Windows`, exe **17:08:54**, pak **17:39:33**, the T-212 UMG-fix
candidate) was put through the 2-client gate harness for the first time (T-214 itself did not
rerun it; the last packaged harness pass was T-200 on the old exe 13:59:24):

`multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -ExePath
Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe -CookedLogsPath
.git\pkg212_harness_logs -MapPath /Game/Maps/LandingBasin` (report `.git/harness_pkg212.md`),
then again into `.git\pkg212_harness_logs2` (report `.git\harness_pkg212b.md`).

## Result: run 1 = 21 PASS / 6 FAIL; run 2 (retry) = 22 PASS / 5 FAIL

Run 1 (report 18:14:54 local):
- FAIL: `Client->server trade accept RPC | TRADE ACCEPT WIRE PROBE FAILED - see server log` and
  the five probes chained after it (cancel, chat, private message, chat refusals, sprint).
- Server log: `12.43.15.324 TRADE ACCEPT WIRE PROBE FAILED - no other funded player to raise
  the offer.`

Run 2 (retry):
- FAIL: `Client->server trade cancel RPC | TRADE CANCEL WIRE PROBE FAILED - see server log` and
  the four chained after it (chat, private message, chat refusals, sprint).
- Server log: the accept probe this time PASSED (`offering 1 credit from
  'Krishna-0955A35F4B9D' so client 'Krishna-7AB741434B64' can accept it`), then
  `13.03.18.634 TRADE CANCEL WIRE PROBE FAILED - no other funded player to raise the offer.`
- 0 fatal/ensure in server and client logs of both runs.

Both are the same root cause, not a gameplay regression: the probe client's pending offer
escrows its credit, and the accept/cancel wire probes need *another* funded, ready player to
raise the next offer.

## Root cause evidence (host persistence offline)

- Both runs' **server** logs start with the host's Nakama auth failing:
  - run 1: `12.42.15.120 Nakama auth failed: socket error:` ... `12.42.15.236 Persistence
    offline for char_Krishna-81EB8CE19089: socket error:`
  - run 2: `13.02.20.434 Nakama auth failed: socket error:` ... `13.02.20.459 Persistence
    offline for char_Krishna-81EB8CE19089: socket error:`
  - the two *clients* then authenticate fine (`Persistence ready for char_Krishna-7AB7...
    (new character)` at 13.02.44 and `Krishna-0955... (new character)` at 13.03.04).
- In the passing T-200 packaged run there were **three** `Persistence ready for` lines (host
  `Krishna-81EB8CE19089 (loaded seq 673)` + 2 clients); in these runs only **two** (the
  clients) - the host never became ready.
- `ULFPersistenceComponent::HandleAuthResult` (LFPersistenceComponent.cpp:386-394) on failure
  sets `State = ELFPersistenceState::Failed` and returns - **no retry**. The host stays offline
  for the whole session.
- Consequence: the trade check's `Ready` list (reporter `ArmTradeSelfCheck`, requires
  persistence Ready + distinct account + stored seq >= 1) only has the two clients; the
  accept/cancel wire probes (reporter lines ~3496-3516, ~3620-3640) look for a funded player
  other than the probe client - the host is ineligible, so the only candidate is the second
  client with its single credit from the trade check. Run 1: that client had 0 after escrow ->
  accept fails. Run 2: it had 1 -> accept passed and spent it -> cancel fails. Matches the
  logs (`Reloaded char_Krishna-0955... after trade: credits=1` then `credits=0`).
- Environment: the dev Nakama container was up and healthy (`StartedAt 11:05:13Z`, 0 restarts;
  docker logs in 12:41:50-12:43:00Z show no entries at all - the host's auth never reached
  it). So the socket error is a client-side connect/auth failure at host startup, timing
  dependent: earlier the same host char loaded fine (T-200) and the dev rendered/headless
  harness runs passed 27/27 (T-211, and headless runs before).

## Suggested fix (not implemented this round)

Retry the dev-bridge authentication with a bounded backoff after a transport/auth failure in
`ULFPersistenceComponent` (e.g. re-arm `IdentityRetryTimer` to call `ConnectAndLoad` a few
times before settling on `Failed`, resetting attempts on success). That makes the host recover
once Nakama is reachable instead of losing persistence for the session. Then rerun the
packaged 2-client harness. Recorded as **KI-047**.

## Limits / notes

- The rest of the packaged verification was green: headless authority 18/0 then 19/0, build
  4/0 (seq 2458), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0
  fatal/ensure (`.git/pkg212_headless.log`); account E2E RESULT PASS (`.git/pkg212_account.log`);
  visual QA 7 shots 1280x720 16:9 with `ui=yes` shots (`.git/pkg212_visualqa.log`) and stats
  (meanLuma 111-118, dark% 0.0-0.4, distinct4bit 141-253); those are recorded in T-214.
- I did not view the packaged images (model has no image input); numeric diff only: 06 vs 07
  differ in 5.74% of pixels from (4,131); 01 vs 06 differ 17.7% (some is world motion).
- Harness runs were `-nullrhi` (no HUD tick, unchanged). The dev-exe rendered harness 27/27
  (T-211) remains valid for that binary (16:44:24); this package binary is 17:08:54.
- Retry note: I did not attempt to make the harness pass by changing probes or resetting
  state; the failure is reported as observed.
