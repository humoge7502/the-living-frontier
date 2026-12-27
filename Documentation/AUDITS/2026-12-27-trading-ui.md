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

## Verified this round

- Editor target, game target and cook all succeed with the new classes.
- Two-client multiplayer harness (all seven gates PASS), including both RPC probes and
  `Server authority checks: 7 passed, 0 failed`.
- Backend trade smoke: 43 passed, 0 failed.

## NOT yet verified (read this before calling trading done)

- **No automated end-to-end trade has been run through the new broker/UI.** The offer -> accept
  -> reload path is written but no test drives it, so its status is IMPLEMENTED, not VERIFIED.
- The panel has not been exercised by a human or an input-level test (text fields, focus, cursor,
  button callbacks).
- One observation from the two-client harness runs: the autotest **`BUILD CHECK C` failed**
  (`funded build did not produce a structure (built 1 -> 1, actor null)`) while the solo
  `demolition_restart_test.ps1` passed the same build check (4 passed, 0 failed; 3 passed,
  0 failed). It reproduced in two 2-client runs. Cause not yet established; it may predate this
  change (the build self-check and the RPC probe both act on a player pawn in the same tick), but
  it is recorded here rather than ignored. The harness gates do not include the build self-check,
  which is why the report shows all gates PASS.

## Deliberate limits

- One active offer for the whole session at a time.
- Credits only in the UI; the backend already supports item escrow, but no item picker is exposed.
- No notification sound or toast when an offer arrives.
- T closes the panel only while keyboard focus is out of the text fields; Close button always works.
- No sweeper for expired offers (unchanged from the backend's documented limit).
