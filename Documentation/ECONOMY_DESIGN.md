# ECONOMY DESIGN — THE LIVING FRONTIER

This document describes the economy **as implemented and verified on 2026-12-26**. Aspirational
systems that do not exist yet are collected at the end under *Not implemented*.

## Currency

- **Credits** (integer). One currency, no wallets or accounts abstraction.
- Server-authoritative: `ALivingFrontierCharacter::Credits` is replicated, and only server code
  may change it (`AddCredits` / `SpendCredits` / `RestoreCredits` no-op without authority).
- Bounds everywhere: `0 … 1,000,000,000` (`MaxCredits` in C++; `MAX_CREDITS` in the backend).

## Where credits come from

| Source | Amount | Where |
|---|---|---|
| Harvest a ferrite node | **5** per harvest (`ALFResourceNode::CreditBountyPerHarvest`) | server-only `Harvest()` |
| Two-party trade | whatever the counterparty offers | `lf_trade_accept` |

There is **no passive upkeep yet**; the first credit sinks are the two Frontier Supply kiosks
below, and player-to-player pricing is available through the Frontier Exchange market (backend).

## Transfers

### Same account — `lf_transfer_credits`

Body `{ fromCharacterId, toCharacterId, amount, idempotencyKey }`. Moves credits between two
characters owned by the same account. One `storageWrite` batch contains both balance records and
an idempotency ledger record (`lf_transfer`), each with the version read at the start of the call —
so a concurrent writer fails the whole batch rather than half-applying.

Evidence: `Tests/Integration/nakama_economy_smoke.mjs` — **18/18**, including replayed key refused
as duplicate, over-budget / unknown-character / self-transfer / negative amount rejected, and a
restart check (`alice=300 bob=400` before and after `docker restart`).

### Between two accounts — trade escrow

`lf_trade_offer` · `lf_trade_accept` · `lf_trade_cancel` (see `Backend/nakama/index.js`).

- **Offer** — `{ tradeId, partnerUserId, fromCharacterId, toCharacterId, giveCredits,
  requestCredits, giveItems?, requestItems? }`.
  `giveCredits` leaves the offerer's balance immediately and is held by the `lf_trade` record.
  `giveItems` likewise leaves the inventory. `tradeId` is the idempotency key: re-sending it
  returns the existing trade (`duplicate: true`), never escrows twice.
- **Accept** — the named counterparty only, with the character named by the offer. One versioned
  batch: pay the offerer `requestCredits`, debit the counterparty, add `requestItems` to the
  offerer, release `giveCredits`/`giveItems` to the counterparty, mark `accepted`.
- **Cancel** — either party, pending trades only; refunds the escrow (credits and items).
  An offer also carries `expiresAt = createdAt + 300 s`; after that an accept answers
  `trade_expired` and refunds the escrow to the offerer in the same call (T-251), and either
  party can still cancel it explicitly. There is no background sweeper for offers nobody touches.
- An accepted trade can be neither accepted nor cancelled again (`trade_not_pending`).

Evidence: `Tests/Integration/nakama_trade_smoke.mjs` — **43/43** on three real accounts (alice,
bob, an interloper), including item escrow (FerriteShard 10 → 6 on offer, both sides receive on
accept, cancel refunds), `insufficient_items` for both offer and accept, and restart survival
(`before alice=300 bob=100 → docker restart → accept → 350/250`).

### Across accounts, offline — Frontier Exchange market (backend, 2026-12-30)

`lf_market_list` · `lf_market_browse` · `lf_market_buy` · `lf_market_cancel` · `lf_market_my_listings`
(see `Backend/nakama/index.js`, collection `lf_market`).

- **List** — `{ listingId, characterId, itemId, count, price }` takes the stack out of the seller's
  inventory immediately (escrow) and writes an `open` listing; `listingId` is the idempotency key.
- **Browse** — open listings, cheapest first, optional `itemId` filter, up to 50 per call (scans at
  most the latest 100 listing records; no pagination).
- **Buy** — `{ listingId, sellerUserId, buyerCharacterId }`: one versioned batch debits the buyer,
  delivers the stack, credits the seller and marks the listing `sold`. A seller cannot buy their own
  listing; buyers short of credits or with a full 64-stack pack are refused with nothing moved.
- **Cancel** — seller only; refunds the stack and marks the listing `cancelled`.
- Every mutation bumps `economyRevision` on the changed characters, so a debounced save built from
  the pre-market document is refused with `economy_conflict` (KI-034 guard).

Evidence: `Tests/Integration/nakama_market_smoke.mjs` — **58/58** on five throwaway accounts,
including escrow-on-list, idempotent replay, oversell/zero-price/unsafe-id refusals, stale-save
refusals, `inventory_full`, `insufficient_credits`, non-seller cancel refusal, a two-buyer race with
exactly one winner and FerriteShard/credit conservation, and restart survival (listing bought after
`docker restart nakama`). **No in-game UI yet** — the market is reachable only through the Nakama
RPCs for now.

## Currency sinks (verified 2026-12-29)

- **Frontier Supply Terminal** - a kiosk beside the basin workbench (world position 420, 180, 55); Interact (E)
  buys one **Field Medkit for 30 credits**, capped at 5 carried. The transaction is server-authoritative
  (`ALFVendorTerminal::TryBuyMedkit`): `SpendCredits` refuses with no mutation when short, the cap is checked
  first, and the client only sends the existing ServerInteract request - there is no client-authored price,
  quantity or target. HUD prompt: `[E] Buy Field Medkit (30 credits, N/5 carried)`.
- **Ferrite cache kiosk** - the second kiosk at (420, -180, 55): Interact (E) buys **5 Ferrite Shard for 20
  credits** (`ALFVendorTerminal::bSellsFerrite`, `FerritePrice` 20, `FerriteAmount` 5). Same server-authoritative
  path as the medkit kiosk (`TryBuyFerrite`: `SpendCredits` refuses with no mutation when short).
- This is the credits -> item direction of the economy. Before it, every transaction paid credits to the
  player; the terminal is the first sink.
## Progression

- **XP curve**: `TotalXpForLevel(N) = 100 * (N-1)^2` (level 2 = 100, level 5 = 1,600,
  level 20 = 36,100). Chosen so the first level-up lands inside the opening harvest run.
- **XP sources**: harvest **25** (`ALFResourceNode::XpPerHarvest`), craft Survey Scanner **120**
  (`ALFWorkbench::XpPerCraft`), craft Field Medkit **60** (`ALFWorkbench::XpPerMedkit`), build Habitat **200**
  (`ALFStructure::XpPerBuild`), build Aether Beacon **120** (`ALFStructure::XpPerBuild` after `ConfigureAsBeacon`).
- `Level` 1…200 and `Xp` 0…100,000,000 — clamped to the same bounds the backend validates.
- Replicated (`Level`, `Xp`), HUD shows "Level N (X XP to go)".
- Level grants a bonus: **+10 maximum health per level above 1**, and each level gained heals 10 health (capped at the new maximum). It unlocks no other content yet.

Evidence: live accumulation `xp 25 → 50 → 75 → 100 → level 2 → 125`, DB row `level 2, xp 125`,
and `Restored ... level=2 xp=100` after a restart (`edf0e50`).

## Recipes (workbench, verified 2026-12-28)

- **Survey Scanner** - 3 x FerriteShard, one-time; extends interact/scan reach from 3.5 m to 6.5 m; +120 XP.
- **Field Medkit** - 2 x FerriteShard; heals 40 health when used (H), capped at max health; max 5 carried; +60 XP; 
  stored as a normal `Medkit` inventory stack and consumed on use.

## Building (structures, verified 2026-12-28)

| Structure | Cost (FerriteShard) | XP | Footprint (m) | Input |
|---|---|---|---|---|
| Habitat | 8 | 200 | 4 x 4 x 3 | B |
| Aether Beacon | 5 | 120 | 1.5 x 1.5 x 8 | Shift+B |

- Both are built through `ALivingFrontierCharacter::TryBuildAtType` (server-only): range-gated
  (`BuildRangeCm` 400 cm + 150 slack), affordability-gated on `ALFStructure::GetCostForType`,
  charged inside `ALFStructure::TryCompleteConstruction`, then registered with the settlement registry.
- Demolition (X, owner only) refunds half the **type's** cost in FerriteShard: 4 for a habitat, 2 for a beacon.
- The world document stores no type field: a beacon's `StructureId` carries the `structb_` prefix
  (habitat keeps `struct_`), and a restore infers the type from it. The id is still deterministic
  from the rounded placement (x_y_z), so a save/restore round trip cannot accumulate duplicates.
- `RestoreStructure` pins the restored actor to the recorded position (`Record.Position`); the
  spawn-time root offset (the mesh sits half its height above the site) is not re-applied.
- **Respawn anchor**: on death a player respawns beside the nearest standing Aether Beacon they own (180 cm to the side of the mast, ground-traced, at its base), instead of the basin spawn (0,0,150). With no owned beacon the basin spawn remains the fallback. Respawn is non-punitive (full health, no item loss).

## Persistence and integrity

- Character documents live in Nakama storage collection `lf_character` with a strictly increasing
  `seq`; replayed idempotency key returns the previous result; a lower seq is refused
  (`stale_sequence`). Writes use compare-and-swap versions.
- Server-side validation of an untrusted document bounds every field (ids, name length, level, xp,
  credits, position, inventory: ≤64 entries, counts 0…1,000,000, no duplicate ids).
- The trade helpers (`parseTradeStacks`, `hasStacks`, `canAddStacks`) enforce the same limits, so a
  trade cannot produce an inventory the next save would reject.
- **Economy revision guard (2026-12-28, T-074):** character documents carry `economyRevision`,
  bumped by `lf_trade_offer` / `lf_trade_accept` / `lf_trade_cancel` / `lf_transfer_credits`
  on every stored record they change. `lf_save_character` refuses a save built from a different
  revision with `economy_conflict`; the game server reloads and re-saves from the stored values
  (and reloads the offerer right after a successful offer). This closes the KI-034 hole where a
  debounced autosave carrying the pre-trade balance overwrote the escrow and created credits.
- Every mutation writes an audit row to `lf_audit_log` (best effort; never fails a committed write).
- Verified recovery: `docker restart livingfrontier-nakama-1` returns committed credits, XP, level,
  inventory and pending escrow unchanged.

## Not implemented (as of 2026-12-26)

- The **Frontier Exchange** has an in-game panel (P, T-223); there is still no market-maker, no
  listing expiry or fees, and browse scans at most 100 records.
- No item durability, equipment, storage containers, or item rarity/economy taxonomy.
- Trade UI exists (the `Trade` input action opens the trade panel; it drives the escrow through server RPCs), but there is no trade history UI, market board or price discovery.
- No background expired-offer sweeper (an expired offer is refunded when someone tries to accept
  it, T-251, or when either party cancels it), and no transaction-history UI (the audit table
  exists but is not surfaced). Trade/transfer/market RPCs share the 120-per-60 s account rate
  limit (T-191).
- No economy balancing data, telemetry, or analytics beyond the audit log.
- Trade creation requires the partner's Nakama account id (`partnerUserId`); there is no friends,
  presence or directory lookup to obtain it.
