# Frontier Exchange — persistent player market RPCs (backend), 2026-12-30

Offline counterpart to the two-party trade escrow: a seller lists an item stack at a price, the
stack is escrowed out of the seller's character document, and any other account can buy it later
(or the seller can withdraw it). Backend-only in this change — no in-game panel yet (same stage
the trade backend was in before its UI landed).

## What was added (`Backend/nakama/index.js`)

New storage collection `lf_market`. One record per listing, keyed by `listingId` under the
seller's account (`permissionRead: 2` public read — a listing is public market data).

| RPC | Body | Effect |
|---|---|---|
| `lf_market_list` | `{ listingId, characterId, itemId, count, price }` | Escrows `count` x `itemId` from the seller character, writes an `open` listing. `listingId` is the idempotency key. |
| `lf_market_browse` | `{ itemId?, limit? }` | Reads up to 100 listing records across all accounts (`storageList(null, ...)`), keeps `open` ones, optional item filter, cheapest first, returns up to 50. |
| `lf_market_buy` | `{ listingId, sellerUserId, buyerCharacterId }` | One atomic versioned batch: buyer debited, buyer receives the escrowed stack, seller credited, listing `sold`. |
| `lf_market_cancel` | `{ listingId, sellerUserId }` | Seller only; refunds the escrowed stack to the listing character; listing `cancelled`. |
| `lf_market_my_listings` | `{}` | The caller's own listings (open/sold/cancelled), newest first, up to 50. |

Integrity rules enforced server-side:

- **Escrow at list time** — the stack leaves the seller's inventory when the listing is written,
  so one stack cannot be sold twice.
- **Idempotency** — re-sending the same `listingId` returns `{duplicate:true}` without a second escrow.
- **Compare-and-swap** — list/cancel present the character record version; buy presents the buyer
  character, seller character and listing versions. Two concurrent buyers cannot both win and a
  half-applied purchase cannot commit.
- **economyRevision** — every mutation bumps the affected character(s) exactly like the trade
  RPCs, so a debounced save built from the pre-market document is refused with `economy_conflict`
  (KI-034 money-creation guard).
- **Validation** — `listingId`/`characterId`/`itemId` must match `[A-Za-z0-9_-]{1,40}`; `count`
  1..1,000,000; `price` 1..1,000,000,000; `limit` 1..50; unknown/short/oversubscribed cases get
  explicit error codes (`insufficient_items`, `insufficient_credits`, `inventory_full`,
  `same_account`, `not_seller`, `listing_not_open`, `listing_not_found`, `character_not_found`,
  `invalid_*`, `conflict`).
- **Audit log** — `market_list:*`, `market_buy:*`, `market_sold:*`, `market_cancel:*` rows in
  `lf_audit_log`.
- Module log line is now `v7: + Frontier Exchange market`; 5 new RPCs registered in `InitModule`.

## Verification (executed 2026-12-30, local Nakama 3.24.0 + PostgreSQL stack)

- `node --check Backend/nakama/index.js` -> exit 0.
- `docker compose restart nakama` -> healthy; Nakama log shows the `lf_market_*` RPCs registered.
- `node Tests/Integration/nakama_market_smoke.mjs` -> **SUMMARY: 58 passed, 0 failed**
  (five throwaway accounts over the realtime WebSocket):
  - listing escrows 4 FerriteShard (10 -> 6); stored `economyRevision` becomes 1 and a stale save
    is refused with `economy_conflict`;
  - replay of the same `listingId` is a no-op (inventory still 6);
  - oversell, `count 0`, `price 0`, unsafe `itemId`, unknown character and `limit 0` all refused
    with nothing moved;
  - browse lists the open listing with seller/price/count/item fields, item filter includes and
    excludes it correctly;
  - seller cannot buy own listing (`same_account`); a 0-credit buyer is refused
    (`insufficient_credits`); a buyer with a full 64-stack pack is refused (`inventory_full`,
    credits unchanged, listing stays open);
  - successful buy: buyer 100 -> 75 credits and receives 4 FerriteShard (keeps Crystal), seller
    credited 25, listing `sold`; stale saves after the buy refused for buyer and seller;
  - sold listing cannot be bought again (`listing_not_open`) and leaves browse; unknown listing
    -> `listing_not_found`;
  - non-seller cancel refused (`not_seller`), seller cancel refunds 2 FerriteShard
    (`cancelled`), second cancel refused;
  - `lf_market_my_listings` shows the sold record (with `buyerUserId`) and the cancelled record;
  - **concurrency**: two different accounts call `lf_market_buy` on the same listing in one
    `Promise.all` -> exactly one `ok:true`, the other `listing_not_open`; **FerriteShard conserved
    (10 total across all five characters)** and **credits conserved (400 total)**.
- **Restart survival** (script `.git/market_restart_check.mjs`, throwaway accounts): listing
  `lst_restart_1798609756492` (2 LumenSeed @ 7) created -> `docker compose restart nakama` ->
  healthy -> `lf_market_browse` still lists it -> `lf_market_buy` succeeds (buyer 30 -> 23
  credits, inventory `[Crystal 1, LumenSeed 2]`).
- Full backend runner `node Tests/run_backend_suites.mjs` (dev stack) -> **7 suites, 203 checks,
  0 failed** (persistence 21, economy 18, trade 56, market 61, characters 22, missions 11,
  authorization 14). Fresh isolated disposable stack with `--world`: **10 suites, 262 checks,
  0 failed** (adds world 25, world_event 15, chat 19; log
  `.git/fresh_stack_world_suites_2026-12-30.log`). `Tests/run_backend_suites.mjs` includes the
  market suite in the default run.

## Economy RPC rate limit (T-191, added 2026-12-30)

Transfer, trade and market RPCs share a fixed-window limit of **120 requests / 60 s per account**
(`ECONOMY_RATE_LIMIT`, `ECONOMY_RATE_WINDOW_MS` in `Backend/nakama/index.js`). The counter is a
Nakama storage record (`lf_ratelimit`, key = account id, `{windowStart, count}`): the first attempt
kept it in module memory and the runtime rejected the assignment (`TypeError: Cannot assign to
read only property 'economyRateCalls'`) — module-level bindings are frozen and each VM has its own
scope. Over-limit calls return `{ok:false, error:'rate_limited'}` and do not write; the bucket
write is best-effort (CAS conflict on a concurrent call = fail open).

Verified by `nakama_market_smoke.mjs` checks 59-61 (fresh account): first 120 `lf_market_browse`
calls `ok:true`, calls 121-125 `rate_limited`, another account still browses (`ok:true`) ->
**SUMMARY: 61 passed, 0 failed**.

## Limits / not done

- **No in-game market UI or C++ client RPCs yet** (no `ULFMarketWidget`, no keybind): players
  cannot reach the market from the game client until a panel and client RPC calls are added.
- `lf_market_browse` scans at most the 100 records Nakama's runtime `storageList` returns in one
  call (no cursor pagination from the JS runtime). A larger market needs an index document or a
  SQL-backed listing table; documented as a known limit rather than hidden.
- No listing expiry, no fee/tax, no price-history chart. Listings have no TTL (the seller can
  cancel any time; a sold listing is closed permanently).
- Rate limiting is per account only (no per-IP), fixed-window (a burst at the window edge is
  possible) and adds one storage read + one write per economy call.
- Pricing is unconstrained gameplay-wise (any price in 1..1e9) — no economy tuning data yet.
- Listings ARE now exposed read-only in `Tools/build-tools/ops_report.mjs` (added later on 2026-12-30, T-185): overview count, listings by status, highest-priced open listings, and a `LF_OPS_HIGH_LISTING` review flag. No moderation actions (remove/ban) exist for listings.
