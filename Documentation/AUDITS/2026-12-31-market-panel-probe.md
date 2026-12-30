# Frontier Exchange client probe (market read + list/cancel round trip) — T-237, 2026-12-31

## What was added

The T-235 client guild probe proved the remote-client `ServerBackendRpc` path for guilds. This
adds the matching **MarketProbe** for the FRONTIER EXCHANGE panel (`ALFAutoTestReporter`,
client-side, stages 49–57 s, right after the guild probe closes its panel):

1. Opens the real market panel with `ToggleMarket()` (P).
2. Pumps the reply inbox + wallet (UMG does not tick under `-nullrhi`) and checks the **browse
   read round trip** (`market probe PASS - browse read round trip ('1. FerriteShard x1 - 5
   credits (seller ...) | ...')`). Any client with no listings still shows `No open listings...`
   which is a valid read.
3. Reads the carried **Ferrite Shard** count from the wallet line
   (`ULFMarketWidget::ParseWalletCount`). If >= 1 it drives the panel's own **List item for
   sale** button (`FerriteShard x1 @ 999999`), checks the status `Listed ...` and the MY
   LISTINGS row `[open] FerriteShard x1`, then drives **Cancel listing** on row 1 and checks
   `Listing cancelled - 1 item(s) returned to your pack.`; with 0 shards it logs
   `market probe SKIPPED - list/cancel (...)` instead of failing.
4. Closes the panel.

Probe hooks on `ULFMarketWidget`: `ProbeRunAction(list|buy|cancel|refresh)`, `ProbeGetStatus`,
`ProbeGetBrowseText`, `ProbeGetMyListingsText`, `ProbeGetWalletText`, `ProbePumpReplies`.
`ALFPlayerController::GetMarketWidget()` exposes the widget. `ParseWalletCount` is covered by the
`LivingFrontier.Social.MarketWidgetHelpers` automation test.

Harness: new gate **Market panel read round trip** (`market probe PASS - market panel opened` +
`... browse read round trip`, no `MARKET PROBE FAILED`) -> **30 gates** (28 after T-235; was 27).

## Verified (exe 01:51:40)

- **2-client harness: 30/30 gates, "Verdict: all checks passed"**
  (`.git/harness_marketprobe.md`).
  - Client 1 carried 5 Ferrite Shards:
    `market probe PASS - browse read round trip ('1. FerriteShard x1 - 5 credits (seller ...)')`
    -> `list requested (FerriteShard x1 @ 999999, carried 5)` ->
    `PASS - list round trip (status 'Listed FerriteShard x1 for 999999 credits.')` ->
    `cancel requested` ->
    `PASS - cancel round trip (status 'Listing cancelled - 1 item(s) returned to your pack.')`.
  - Client 2 carried 0: browse read PASS, `market probe SKIPPED - list/cancel (carried Ferrite
    Shard 0, browse ok 1)`.
  - Guild gate (T-235) still PASS on both clients.
- Unreal automation **15/15 Success** (`.git/automation_marketprobe.log`), including the new
  `ParseWalletCount` checks.
- Visual QA was not re-run for this task: only probe/test/harness code changed, no widget UI.

## Not asserted / open

- The **buy** click path (needs a second funded account listing an item the buyer can afford) is
  not probed; the backend buy path stays covered by the market smoke test.
- List/cancel depends on the client carrying a Ferrite Shard (the RPC harvest probe leaves the
  client with shards in this harness; client 2 had none and skipped).
- The probe lists at 999999 credits so no other player buys it before the cancel.
