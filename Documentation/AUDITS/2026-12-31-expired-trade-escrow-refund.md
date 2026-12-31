# Expired trade offer refunds its escrow on accept (T-251) — 2026-12-31

**Issue (KI-025 residual).** Trade offers carry `expiresAt = createdAt + 300 s`. Acceptance after
expiry was refused with `trade_expired` — *"the offer expired; the offerer can cancel it to
reclaim the escrow"* — so the offerer's escrowed credits/items stayed locked until they noticed
and cancelled by hand. If the offerer had gone offline, the escrow sat in the trade record
indefinitely.

**Change (`Backend/nakama/index.js`, module v10).**
- New `refundExpiredTrade(nk, logger, actorUserId, trade, tradeRec)`: the same two-record CAS
  write as `lf_trade_cancel` (character record + trade record, `status: 'expired'`, `closedAt`,
  `economyRevision` bumped via `nextEconomyRevision`, items returned with `addStacks`), audit
  action `trade_expire_refund:<credits>`. Returns `{ok:true}` or `{ok:false, error}` for
  `character_not_found` / `inventory_full` / `conflict`.
- `lf_trade_accept` on an expired pending offer now calls it and still answers `trade_expired`:
  `"the offer expired; the escrow was refunded to the offerer"`. If the refund cannot complete
  (offerer's pack full, or a CAS conflict) the message says so and keeps the old advice:
  `"the offer expired; the escrow could not be refunded (<error>) - the offerer can cancel it to
  reclaim the escrow"`. No other path changed (accept/offer/cancel logic untouched).
- `lf_health.version` 9 → 10.
- A background sweeper for offers nobody touches is still not present (documented in
  `ECONOMY_DESIGN.md`).

**Test.** New `Tests/Integration/nakama_trade_expiry_slow.mjs` — deliberately **not** in the
default runner (`run_backend_suites.mjs` globs `*_smoke.mjs`) because it waits out the real 300 s
TTL (~5.3 min). Run by hand with `node Tests/Integration/nakama_trade_expiry_slow.mjs`.

## Verified

- `node --check Backend/nakama/index.js` OK; `docker compose restart nakama`, healthcheck 200.
- Default backend suites after restart: **8 suites passed, 0 failed** (persistence 21, economy 18,
  trade 56, market 61, guilds 57, characters 22, missions 11, authorization 22).
- Slow expiry test (`.git/trade_expiry_slow.log`): **12 passed, 0 failed, exit 0** —
  - offer escrowed 200 credits + 1 FerriteShard (offerer: 500 → 300 credits, inventory empty);
  - waited 302 s; `lf_trade_accept` returned `trade_expired` with
    `"the offer expired; the escrow was refunded to the offerer"`;
  - offerer back to **500 credits**, **FerriteShard 1**, `economyRevision` 2;
  - bob's balance untouched (100); retry → `trade_not_pending` ("trade is already expired"),
    balance unchanged (no double refund).

## Limits

- Refund only happens when an accept is attempted after expiry or a party cancels; offers that
  nobody touches stay pending (a sweeper would need a background job or a list query).
- The refund can be refused if the offerer's inventory is full (then the offer stays pending and
  the offerer can still cancel); not exercised by the test.
- The in-game trade panel was not re-saved/restarted against this module; the client is unchanged
  (it already surfaces the server `message`).
