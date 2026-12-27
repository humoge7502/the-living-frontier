# Trading UI: in-game offer / accept / cancel over the backend escrow

Date: 2026-12-27

## What this adds (KI-025, first in-game trading surface)

Until now `lf_trade_offer / lf_trade_accept / lf_trade_cancel` were backend-only: tested with
Node scripts, but no player could reach them from the game. This change adds the missing client
and server glue.

Shipped path:

- **Trade panel** — `ULFTradeWidget` (new, all-C++ UMG, same pattern as the HUD). Shows the
  player's credits, the active offer and its message, two credit fields, and
  Offer / Accept / Cancel / Close buttons. Opened with the new `Trade` action (key **T**) via
  `ALFPlayerController::ToggleTrade`, which switches to GameAndUI input with a visible cursor
  while the panel is open.
- **Player controller** — `ALFPlayerController` (new) is the game mode's `PlayerControllerClass`;
  it binds only the Trade action. Gameplay verbs stay on the character.
- **Trade broker** — `ALFTradeSession` (new, replicated actor, spawned by the game mode in every
  server session) holds one active offer at a time, picks the counterparty (the nearest other
  connected player within 25 m whose persistence is ready), generates the trade id, and mirrors
  offer / status / message to clients.
- **Server RPCs on the persistence component** — `ServerRequestTrade(give, request)`,
  `ServerAcceptTrade()`, `ServerCancelTrade()`. Clients send no counterparty id, no trade id and
  no owner id: the server decides all three. `SetIsReplicatedByDefault(true)` is now set on the
  component so its RPCs are callable from the owning client's pawn.
- **Backend calls** — `ULFPersistenceComponent::TradeOffer / TradeAccept / TradeCancel` submit the
  existing escrow RPCs through each player's own authenticated Nakama client (the offerer's
  client sends the offer, the counterparty's client accepts).
- **Post-trade sync** — after an accepted or cancelled trade, `ReloadAfterTrade()` re-reads both
  characters from the backend and updates credits/inventory/progression locally *without*
  restoring position, so the next save cannot overwrite the traded credits with stale state.
- `ULFNakamaClient::GetUserId()` exposes the authenticated account id, needed to name the offerer
  as owner when the counterparty accepts.

No backend change was needed: the escrow, idempotency, expiry and atomic accept already existed
and were covered by `Tests/Integration/nakama_trade_smoke.mjs` (re-run this round: 43 passed,
0 failed).

## Verified

- Editor target, game target and cook all succeed with the new classes.
- Two-client multiplayer harness: all gates PASS, including both RPC probes and
  `Server authority checks: 7 passed, 0 failed`.
- Backend trade smoke: 43 passed, 0 failed.
- **End-to-end trade check (server-driven, two real players) PASSES.** The autotest now arms a
  trade after the probe checks: it picks two connected characters whose persistence is Ready,
  moves the partner next to the offerer, calls the broker's offer (1 credit) and then accept,
  and waits for the reload. Server log from the run in `/Documentation/AUDITS/2026-12-27-trade-e2e-2client-b.md`:

```
trade check armed - offerer '...' (480 credits) offers 1 to partner '...' (15 credits).
LF Trade: Offer sent to Krishna-12638AE648B4. Give 1, request 0.
trade check - offer is pending; partner accepting.
LF Trade: Trade accepted: Krishna-81EB8CE19089 gave 1, received 0.
trade check PASS - offer accepted and reloaded; offerer credits 480 -> 479, partner 15 -> 16.
```

  Backend (Postgres storage) confirms the same after the run: `char_Krishna-81EB8CE19089`
  credits 479, `char_Krishna-12638AE648B4` credits 16, and the `lf_trade` record is
  `"status": "accepted", "giveCredits": 1`. So the movement is not just in-memory.
- **Defect found and fixed on the way**: `ULFNakamaClient`'s `UserId` was empty on every client
  (log: `Nakama realtime socket connected (user ).`). The auth response in this Nakama version
  has no `user` object; the account id is the `uid` claim inside the JWT payload. Added
  `UidFromToken()` (base64url decode of the payload) as fallback and verified non-empty ids in
  the log.
- The harness now has an `In-game trade (offer/accept/reload)` gate that fails on
  `TRADE CHECK FAILED` or if the check never ran.
- **`BUILD CHECK C` failure explained**: the two runs that showed
  `funded build did not produce a structure (built 1 -> 1, actor null)` were run while the other
  agent's harness was also running game processes on the same port and log files (processes
  appeared mid-run and the log was deleted by the other run). With the harness run alone, the
  build self-check is `4 passed, 0 failed` and check C passes (2-client run at 17:34). Not a
  product defect; it is a coordination hazard between concurrent test runs. Added `UE_LOG`
  lines on each `TryBuildAt` refusal path so a future failure names its reason instead of
  returning null silently.

## NOT yet verified (read this before calling trading done)

- The **panel's buttons and text fields** have not been exercised by a human or an input-level
  test. The end-to-end check above drives the broker and backend calls directly (not through
  button clicks), so the UI wiring compiles but its click handlers are untested.

## Client-originated trade RPC over the wire (two real clients)

The broker path was first proven server-side; the client -> server leg is now proven too. After
the end-to-end trade check the autotest arms a trade wire probe: the remote client calls
`ServerRequestTrade(1, 0)` on its own persistence component - the same call the trade panel's
Offer button makes - and the server decides pass/fail from whether that produced a pending offer
in the broker. Two-client harness (-RunSeconds 90), report
`Documentation/AUDITS/2026-12-27-trade-wire-2client.md`:

```
[PASS] In-game trade (offer/accept/reload): trade check PASS - offer accepted; credits moved and were reloaded into both characters
[PASS] Client->server trade RPC: trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer
```

Server log:

```
trade wire probe armed for client pawn 'LivingFrontierCharacter_2147482056' - waiting for its ServerRequestTrade RPC.
trade wire probe PASS - a client-originated ServerRequestTrade produced a pending offer.
```

Client logs (both remote clients fired; one got "no other connected player is close enough",
the other produced the offer):

```
LFAutoTest CLIENT: trade wire probe firing ServerRequestTrade(1, 0) shot 1 (net mode 3).
```

The probe offer is then cancelled as its offerer and the escrow returned (`Offer cancelled; the
escrow was returned to its owner.`), so the check leaves no open trade.

## Accept and cancel over the wire too

The offer was only the first verb. A replicated step counter (`TradeWireStep`: 1 = request,
2 = accept, 3 = cancel) now drives the remote client through all three, one at a time, and the
server judges each step from broker state. For accept and cancel the server raises the offer from
a *different* funded player and stands the client next to them, so the client really is the named
counterparty. Harness (-ClientCount 2 -RunSeconds 100), report
`Documentation/AUDITS/2026-12-27-trade-accept-cancel-wire-2client.md`:

```
[PASS] Client->server trade RPC: trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer
[PASS] Client->server trade accept RPC: accept wire probe PASS - client-originated ServerAcceptTrade settled the offer
[PASS] Client->server trade cancel RPC: cancel wire probe PASS - client-originated ServerCancelTrade closed the offer
```

Server log, in order:

```
trade wire probe armed for client pawn '...' - waiting for its ServerRequestTrade RPC.
trade wire probe PASS - a client-originated ServerRequestTrade produced a pending offer.
trade accept wire probe armed - offering 1 credit from 'Krishna-81EB8CE19089' so client 'Krishna-FDC6FBFE4157' can accept it.
trade accept wire probe - offer is pending to 'Krishna-FDC6FBFE4157'; the client now fires ServerAcceptTrade.
trade accept wire probe PASS - a client-originated ServerAcceptTrade settled the offer.
trade cancel wire probe armed - offering 1 credit from 'Krishna-81EB8CE19089' so client 'Krishna-FDC6FBFE4157' can cancel it.
trade cancel wire probe PASS - a client-originated ServerCancelTrade closed the offer.
```

All three trade Server RPCs are therefore exercised from a real remote client against the live
backend, not only called server-side.

## Deliberate limits

- One active offer for the whole session at a time.
- Credits only in the UI; the backend already supports item escrow, but no item picker is exposed.
- No notification sound or toast when an offer arrives.
- T closes the panel only while keyboard focus is out of the text fields; Close button always works.
- No sweeper for expired offers (unchanged from the backend's documented limit).
