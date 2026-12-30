# 2026-12-30 - Controlled auth-failure test: KI-047 retry verified; delayed startup exposes a discovery/trade check ordering race (T-219, KI-048)

## What was done

A controlled reproduction of the KI-047 scenario on the dev exe **19:53:34** (the T-216
retry fix is in it):

1. `docker stop livingfrontier-nakama-1` (dev Nakama down; stop took 1.9 s), then the 2-client
   harness (`multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -ReportPath
   .git/harness_r136_authtest.md`) was started.
2. The server log was watched for `Persistence auth failed`; when it appeared, Nakama was
   started again (`docker start ...`; a fresh start's `/healthcheck` answered 200 after 1.4 s
   in a prior measurement).

## Result: the retry works (KI-047 verified)

Server log (`Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`):

- `[14.54.50:957] Warning: Persistence auth failed for char_Krishna-81EB8CE19089 (no response
  from backend); retry 1/6 in 2 s.`
- `[14.54.52:874] Persistence ready for char_Krishna-81EB8CE19089 (loaded seq 701)` - the
  first retry succeeded **1.9 s** after the logged failure; the host's persistence was restored
  and it loaded its character (`Restored char_Krishna-81EB8CE19089: 2 stack(s), scanner=yes,
  credits=1940, level=189 xp=3534840, seq 701`).
- Clients then ready: `Persistence ready for char_Krishna-836CCB3D4FDB (new character)` at
  14.54.56 and `char_Krishna-133B697C4B94` at 14.55.03. Host + 2 clients all ready.
- So the T-216 `HandleAuthResult` retry branch ran (`retry 1/6`) and recovered instead of the
  host staying `Failed` for the session as it did on the pre-fix package (T-215). **KI-047
  fix verified.**

## But the harness run still failed: 19 PASS / 8 FAIL - a different, probe-ordering race

- `In-game trade (offer/accept/reload) | FAIL | TRADE CHECK FAILED - see server log`, and 7
  gates chained after it (trade wire/accept/cancel, chat, private message, chat refusals,
  sprint).
- Server log: `14.55.02.685 trade check armed - offerer 'LivingFrontierCharacter_2147482358'
  (1945 credits) offers 1 to partner 'LivingFrontierCharacter_2147482095' (5 credits)` ...
  then `14.55.03.550 LF discovery: Site_Basin_Anomaly surveyed ... by
  LivingFrontierCharacter_2147482095 ... credits 40` / `discovery check B pass ... credits 6
  -> 46` - i.e. the discovery self-check paid the partner **+40 mid-trade**. The trade check
  then reported `TRADE CHECK FAILED - status 'accepted', offerer credits 1944 (was 1945),
  partner credits 46 (was 5)`.
- Cause: the discovery self-check (14 s timer + retries, teleports/scans and pays credits) and
  the trade check (armed 2 s after the demolish probe) are independent. Normally discovery
  settles first; here the host's delayed auth held the discovery check back (waiting for a
  second fresh client) until after the trade arm, so its +40 credit payout landed inside the
  trade window. Test-harness ordering race, not a gameplay bug - the trade itself completed
  (`status 'accepted'`).

## What I changed (KI-048, not yet compiled)

- `LFAutoTestReporter.h`: `bool bDiscoverySelfCheckSettled = false;` and
  `int32 TradeDiscoveryWaitRetries = 0;`
- `LFAutoTestReporter.cpp`: set `bDiscoverySelfCheckSettled = true` after the
  `discovery self-check complete` log and in the "discovery self-check skipped" path. At the
  start of `ArmTradeSelfCheck` (after the authority check): while
  `!bDiscoverySelfCheckSettled && TradeDiscoveryWaitRetries < 150`, increment and re-arm
  `ArmTradeSelfCheck` in 1 s; reset the counter once settled.
- **Build attempt failed before this change compiled**: Editor target FAILED with
  `LFPlayerController.cpp(584): error C4458: declaration of 'Character' hides class member`, in
  the other agent's concurrently edited guild-UI WIP (`LFPlayerController`, new
  `LFGuildWidget.*`). The Game target reported OK but the exe stayed 19:53:34 (unchanged), so
  the KI-048 change is **not compiled and not verified**. A rebuild + the controlled test
  rerun are owed once the other agent's WIP compiles.

## Limits / notes

- Controlled failure: dev Nakama stopped ~17 s (20:24:35-20:24:52 local) and restarted; the
  dev Nakama reached `/healthcheck` 200 in 1.4 s after a fresh start (measured just before).
  This affects the shared dev backend briefly; no data was modified.
- Harness run result under the controlled failure is **19/27**, not a pass (the discovery/
  trade race above); the T-218 package run (no auth failure) was 27/27.
- The retry was verified at the log level (retry 1/6 -> ready) and by the host loading seq 701;
  no retry-exhaustion path was tested.
