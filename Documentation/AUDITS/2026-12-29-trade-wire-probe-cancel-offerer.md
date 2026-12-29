# 2026-12-29 - KI-035 resolved: trade wire probe cancels the actual pending offerer (T-153)

## Symptom

Two consecutive 2-client harness runs in round 117 (`.git/harness_r117.md`, `.git/harness_r117b.md`,
exe 13:09:41 / 13:44:02) both came back **21 PASS / 5 FAIL**. The failures all chained from
the trade accept-wire probe:

```
trade wire probe PASS - a client-originated ServerRequestTrade produced a pending offer.
LF Trade: Only a party to this trade can cancel it.
trade accept wire probe armed - offering 1 credit from 'Krishna-81EB8CE19089' so client 'Krishna-...'
LF Trade: A trade is already in progress.
TRADE ACCEPT WIRE PROBE FAILED - the offer went to 'Krishna-81EB8CE19089', not the armed client ...
```

then `Client->server trade cancel RPC`, `Client->server chat RPC`, `Chat validation refusals`,
`Client->server sprint RPC` were skipped (chained). The e2e trade check, authority (19/0),
discovery (4/0 incl. check D) and all panel probes passed in those runs.

## Root cause

`ALFAutoTestReporter::ArmTradeWireProbe` sets the replicated `TradeWireStep = 1`; **both**
clients see it and fire `ServerRequestTrade(1, 0)` on their own persistence component after
1.5 s. The first request to reach the server's `ALFTradeSession::HandleOfferRequest` becomes the
offerer; the broker's pending offer can therefore belong to the OTHER client than the one the
probe recorded in `TradeWireClientComponent` (the ProbeController's pawn).

`PollTradeWireProbe` then saw `Session->bTradePending` -> PASS and called
`Session->HandleCancelRequest(TradeWireClientComponent)` - but that component was not the
offerer or the partner of the pending offer, so `HandleCancelRequest` refused it
("Only a party to this trade can cancel it."), `bTradePending` stayed true, and 2 s later
`ArmTradeAcceptWireProbe` -> `HandleOfferRequest` hit "A trade is already in progress."; the
accept poll saw the OLD pending trade (partner = the server host) and reported
"the offer went to ..., not the armed client". This is the same family as KI-035's suspicion
(the replicated wire step makes both clients act while the probe armed only one).

## Fix

- **`LFTradeSession.h/.cpp`**: public read-only accessors
  `ULFPersistenceComponent* GetPendingOfferer() const` and `GetPendingPartner() const`
  (defined out-of-line in the .cpp because the header forward-declares the persistence
  component), returning the weak pointers of the currently pending offer. No trade behaviour
  changes.
- **`LFAutoTestReporter.cpp`** (`PollTradeWireProbe`, PASS branch): cancel the probe offer as
  `Session->GetPendingOfferer()` - the ACTUAL offerer of the pending trade - with a fallback to
  `TradeWireClientComponent` when no pending offerer is available. The accept/cancel/chat/sprint
  probes are unchanged.

## Verification (executed 2026-12-29, local)

- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 232.81 s; Game Succeeded 135.86 s;
  exe 17:03:00; exit 0. (The tree at build time included the other agent's T-152 full-survey
  bonus + discovery check E - then uncommitted, committed as `47c50a2` - which is therefore in
  the exe under test. Their later mission WIP was not built.)
- **2-client harness, run 1** (`.git/harness_r119.md`): **26/26 gates PASS**, authority
  **19 passed / 0 failed**. Log: `trade wire probe PASS` at 11:35:59.158 -> `Offer cancelled; the
  escrow was returned to its owner.` at 11:35:59.270 (previously the "Only a party..." refusal),
  `trade accept wire probe armed` 11:36:01.142 -> `offer is pending to 'Krishna-75B387AB486B'` ->
  `trade accept wire probe PASS` 11:36:04.213. All four previously failing gates PASS.
- **2-client harness, run 2** (`.git/harness_r119b.md`): **26/26 gates PASS**, authority 19/0,
  `accept wire probe PASS`. Same log sequence (`trade wire probe PASS` -> `Offer cancelled`
  164 ms later -> accept probe armed -> PASS).
- **Automation**: `UnrealEditor-Cmd ... Automation RunTests LivingFrontier; Quit` ->
  **Found 10 automation tests, 10 Success / 0 Fail** (`.git/automation_r119.log`).
- Before the fix the same two-probe sequence failed in two consecutive runs (21/5 x2); after the
  fix two consecutive runs are 26/26.

## Residual / limits

- The original KI-035 observation (T-104, `no pending offer arrived ... insufficient_credits:
  balance 0 is below the offered 1`) was a different failure surface: the client that fired
  first had 0 credits and its failed RPC message surfaced in the poll. Both clients still race
  `ServerRequestTrade`; the fix addresses the "pending offer left behind by the other client"
  mode. Not re-verified against the 0-credit mode (not reproduced since).
- A stray `Only a party to this trade can cancel it.` line still appears later in the log,
  during the cancel-wire probe phase (a replicated client `ServerCancelTrade` shot arriving
  after the trade was already closed); it does not fail any gate - the legit cancel follows and
  the cancel-wire gate passes.
- The harness still uses `-nosound` and `-nullrhi`; this task changed no gameplay behaviour.
- No automation test covers the trade-wire probe (harness-only evidence).
