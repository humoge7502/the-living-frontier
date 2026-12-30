# Frontier Exchange in-game panel (P) + shared backend-RPC plumbing — T-223, 2026-12-30

## What existed

The Frontier Exchange backend was implemented and tested (T-181, T-184, T-191, T-193):
`lf_market_list` (escrows the stack out of the seller at list time, listingId idempotency key),
`lf_market_browse` (open listings, cheapest first, optional item filter), `lf_market_buy`
(atomic buyer debited + item delivered + seller credited), `lf_market_cancel` (seller-only
refund), `lf_market_my_listings`. The economy bucket rate-limits all five (120 / 60 s per
account). The game client had no market surface.

## What was built

- **`ULFMarketWidget`** (all-C++ UMG, `LFMarketWidget.h/.cpp`): the **FRONTIER EXCHANGE** panel
  opened with **P**.
  - Wallet line (live from the replicated pawn): `Credits N | Ferrite Shard N | Field Medkit N`.
  - SELL AN ITEM — item id (FerriteShard / Medkit), count (1–1,000,000), price
    (1–1,000,000,000) inputs + `List item for sale` (client-generated `lst_<12 hex>` idempotency
    key).
  - BUY — numbered browse rows `1. FerriteShard x4 - 25 credits  (seller <id>)` + `Listing
    number` input + `Buy listing`.
  - MY LISTINGS — numbered rows with status (`[open] / [sold] / [cancelled]`) + `Your listing
    number to cancel` + `Cancel listing` (only open rows can be cancelled).
  - `Refresh`, `Close (P / Esc)`; 30 s auto-refresh while open (the market reads share the
    economy rate-limit bucket, so the poll is lazy).
- **Generalised backend RPC** (renamed from the T-220 guild-only version):
  `ALFPlayerController::ServerBackendRpc` (Server, Reliable, WithValidation) now allowlists the
  seven `lf_guild_*` **and** five `lf_market_*` RPC ids (payload <= 512 chars);
  `ClientBackendReply` / `ConsumeBackendReply` replace the Guild-named reply pair; the guild
  widget was updated to the new names.
  - **Server-side identity patch:** for the RPCs that name an acting character/account the server
    overwrites the client's fields from its own persistence component — `characterId`
    (guild create/join, market list), `buyerCharacterId` (market buy), `sellerUserId` (market
    cancel, from the authenticated account user id) — so a forged payload cannot spend another
    character's items. The payload must be a JSON object; local refusals use the backend's
    `{"ok":false,"error":...,"message":...}` shape.
  - **Post-mutation reload:** after a successful `lf_market_list` / `lf_market_buy` /
    `lf_market_cancel` the server calls `ULFPersistenceComponent::ReloadAfterTrade()` (the
    existing post-escrow re-read) so the settled credits/inventory are loaded before the next
    debounced save can overwrite them.
- **Controller/input:** `ToggleMarket / OpenMarket / CloseMarket / IsMarketPanelOpen`, `Market`
  action mapped to **P** (`DefaultInput.ini`), Escape closes the market panel before opening
  Settings.
- **HUD legend:** first line now ends `... | H medkit | P exchange` (verified in frame, not
  clipped).
- **`LFVisualCapture`:** `ELFCapturePanel::Market` + shot `19_market_panel` (19 shots total).
- **Automation test** `LivingFrontier.Social.MarketWidgetHelpers`: listing id shape, integer
  range parsing (digits only, bounded, overflow-safe), payload builders, browse / my-listings
  parsing (rows + statuses + empty states + error codes), reply parsing (ok / error / transport).

## Verified (exe 21:47:00)

- Build Both OK.
- **Unreal automation 15/15 Success** (`.git/automation_market.log`), including
  `LivingFrontier.Social.MarketWidgetHelpers` and the guild helper test.
- **`-lfvisualqa` 19 shots** (`.git/lfqa_market.log`, 22:34). `LFQA_19_market_panel.png` shows
  the panel with **real backend data**: the wallet line (`Credits 0 | Ferrite Shard 0 | Field
  Medkit 0`), an actual open listing from the dev stack
  (`1. FerriteShard x1 - 5 credits (seller b45c56f6-...)`) and `You have no listings yet.` —
  both replies came through `ServerBackendRpc -> server CallBackendRpc -> lf_market_browse /
  lf_market_my_listings -> ClientBackendReply`. `LFQA_18_guild_panel.png` from the same run still
  shows the guild status lines after the shared-RPC refactor (`Not in a guild...`, `No guilds
  yet - create the first one.`).
- Backend mutation/isolation coverage unchanged: market smoke 61/61, guild smoke 56/56,
  authorization probe 22/22 (T-184, T-191, T-198B, T-208).

## Not asserted / open

- **No scripted click test of list / buy / cancel** from the panel (the handlers call the same
  `ServerBackendRpc` path the read round trip proved; the backend mutations are covered by the
  market smoke test). In particular the `ReloadAfterTrade` call after a settled purchase is not
  directly asserted by a scripted run.
- The seller id in a browse row is the account GUID (functional, not pretty).
- Input placeholders are low contrast (same class as the guild / trade / main-menu fields).
- Panel is opaque and centred: it covers the left HUD column where they intersect.
- A seller's own client does not learn about a sale until it browses/refreshes (no push).
