# Multiplayer harness run - 2026-12-29 02:07:20

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 133, client 2=tick 134 |
| Server authority checks | PASS | 16 passed, 0 failed |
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

## Feature under test - authority check 17: supply terminal carried-cap refusal (T-110)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 02:03:54 (the shared tree also held the other agent's uncommitted `LFChatWidget` WIP at build time; the committed change is only `Game/Source/LFGameplay/Private/LFAutoTestReporter.cpp` plus docs).
- What changed: `ALFAutoTestReporter::RunAuthoritySelfCheck` gains check 17, which proves the supply terminal's carried-cap gate. It teleports the pawn beside the terminal, fills the carried Medkits to `CapVendor->MaxMedkits` (5) with `AddResource` (the inventory has no natural clamp - the cap lives in the terminal/workbench) and tops credits up to at least `MedkitPrice`; then calls `Pawn->TryInteractWith(CapVendor)` (the production, server-only, range-checked interaction path) and asserts it returned false, credits are unchanged and the Medkit count is unchanged. Afterwards carried medkits, wallet and position are restored exactly.
- Check 16 (T-104) proves a purchase charges 30 credits and adds one Medkit; check 17 proves the cap refusal spends nothing.
- Server log from this run: `authority check 17 pass - supply terminal refused the purchase at the carried cap with nothing spent (credits 1462, medkits 5).`
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **16 passed / 0 failed**, demolish probe PASS, all trade-wire gates PASS.
- Not asserted: the insufficient-credits refusal branch (the check ensures enough credits so the cap is the gate under test); the state before/after in a saved document (wallet and medkits are restored in memory; the debounced save writes the restored balance).