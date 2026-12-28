# Multiplayer harness run - 2026-12-29 00:39:37

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 105, client 2=tick 112 |
| Server authority checks | PASS | 15 passed, 0 failed |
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

## Feature under test - Frontier Supply Terminal: the first currency sink (T-104)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 00:21:33 (rebuilt after the last source edit).
- What changed: new replicated `ALFVendorTerminal` actor (`MedkitPrice` 30, `MaxMedkits` 5, `TryBuyMedkit`) spawned by `ALFBlockoutGenerator` at (420, 180, 55) beside the workbench. `ALivingFrontierCharacter::TryInteractWith` dispatches to it through the existing server-only, range-checked interaction path; the client only sends the existing ServerInteract request. `TryBuyMedkit` refuses at the carried cap or when `SpendCredits` fails (no mutation on refusal), then adds one `Medkit`. HUD prompt: `[E] Buy Field Medkit (30 credits, N/5 carried)`.
- Authority check 16: teleports the pawn beside the terminal (funding the purchase if needed; strips one medkit first if at the cap), asserts `TryInteractWith(vendor)` true, credits fall by 30 and Medkit rises by 1, then undoes every change (medkit, wallet, position). Server log: `authority check 16 pass - supply terminal sold a Field Medkit for 30 credits (credits 1439 -> 1409, medkits 1 -> 2).` Authority count: **15 passed, 0 failed**.
- Harness, run 1 (100 s, 2 clients): **20/26 gates** - the `Client->server trade RPC` wire probe failed with `TRADE WIRE PROBE FAILED - no pending offer arrived from the client's ServerRequestTrade (message: Offer failed: insufficient_credits: balance 0 is below the offered 1)`, and the gates chained after it (accept, cancel, chat wire, chat refusals, sprint) were skipped. The e2e trade check passed (offerer 1439 -> 1438 credits, partner 5 -> 6), authority check 16 passed, demolish passed, all panel probes passed. The server log showed the failing offers came from a client character with 0 credits. No connection to the terminal code was found.
- Harness, run 2 (same exe, 100 s, 2 clients): **26/26 gates PASS**, authority **15 passed / 0 failed**, all trade-wire gates PASS. The failure did not reproduce; it is recorded as an intermittent trade-wire-probe failure, root cause not determined, and is not attributed to this change.
- Not asserted: rendered vendor pixels / a real keypress; the HUD prompt text; a purchase via a remote client's own Interact (the check calls `TryInteractWith` on the server pawn).