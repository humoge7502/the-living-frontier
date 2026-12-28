# Multiplayer harness run - 2026-12-29 02:57:13

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 132, client 2=tick 133 |
| Server authority checks | PASS | 17 passed, 0 failed |
| Client inventory writes refused | PASS | 2 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |
| Client->server demolish RPC | PASS | demolish probe PASS - client-originated ServerDemolish destroyed the probe structure |
| In-game trade (offer/accept/reload) | PASS | trade check PASS - offer accepted; credits moved and were reloaded into both characters |
| Client->server trade RPC | PASS | trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer |
| Client->server trade accept RPC | PASS | accept wire probe PASS - client-originated ServerAcceptTrade settled the offer |
| Client->server trade cancel RPC | PASS | cancel wire probe PASS - client-originated ServerCancelTrade closed the offer |
| Client->server chat RPC | PASS | chat wire probe PASS - client-originated ServerSay published the marker under the client name |
| Chat validation refusals | PASS | refusal self-check PASS - empty, whitespace-only and oversized refused; newline collapsed |
| Client->server sprint RPC | PASS | sprint wire probe PASS - client-originated ServerSetSprinting raised the server pawn's MaxWalkSpeed |
| Settings panel (Escape open/close) | PASS | settings probe PASS - Escape handler opened and closed the panel on both clients |
| Settings quality preset applied | PASS | settings quality probe PASS - preset 1 applied and engine scalability level changed |
| Main menu open/close | PASS | main menu probe PASS - opened and closed on both clients |
| Inventory panel open/close | PASS | inventory probe PASS - opened and closed on both clients |
| Map panel open/close | PASS | map probe PASS - opened and closed on both clients |
| Social panel open/close | PASS | social probe PASS - opened and closed on both clients |
| Character sheet open/close | PASS | character sheet probe PASS - opened and closed on both clients |
| Settlement panel open/close | PASS | settlement probe PASS - opened and closed on both clients |
| HUD scale accessibility | PASS | hud scale probe PASS - 1.3 applied then restored on both clients |
| Mission panel open/close | PASS | mission probe PASS - opened and closed on both clients |
| Crafting panel open/close | PASS | crafting probe PASS - opened and closed on both clients |
| World event chat announcement | PASS | world event announced in the chat relay as FRONTIER |

**Verdict: all checks passed.**

---

## Feature under test - second currency sink: Ferrite cache kiosk (T-113)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 02:51:22 (reported "Target is up to date" against the tree after the edits; the exe is newer than the last source edit 02:49:36). The shared tree also contained the other agent's uncommitted settings/volume WIP; the commit stages own-only blobs for `LFGameHUDWidget.cpp` and `LivingFrontierCharacter.cpp` so their hunks are not swept.
- What changed: `ALFVendorTerminal` gains a replicated `bSellsFerrite` variant with `FerritePrice` 20 and `FerriteAmount` 5, `TryBuyFerrite` (SpendCredits refuses with no mutation when short; then AddResource FerriteShard 5) and `TryBuy` (dispatches). `ALFBlockoutGenerator` spawns the second kiosk at (420, -180, 55) beside the medkit kiosk and sets `bSellsFerrite`; `TryInteractWith` calls `TryBuy`; the HUD prompt shows `[E] Buy Ferrite cache (5 Ferrite Shard for 20 credits)` for that kiosk.
- Authority checks: 16/17 now explicitly pick the medkit kiosk (`!bSellsFerrite`). New check 18 finds the `bSellsFerrite` kiosk, teleports beside it, funds a purchase if needed, calls `TryInteractWith`, asserts credits -20 and Ferrite Shard +5, then restores ferrite, wallet and position exactly.
- Server log from this run: `authority check 18 pass - Ferrite cache kiosk sold 5 Ferrite Shard for 20 credits (credits 20 -> 0, ferrite 0 -> 5).` Authority count: **17 passed, 0 failed**.
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **17 passed / 0 failed**, demolish probe PASS, all trade-wire gates PASS.
- Not asserted: rendered pixels / prompt text; a real keypress; the insufficient-credits refusal for the cache kiosk (the check funds the purchase so the sale is the gate under test).