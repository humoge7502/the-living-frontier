# Multiplayer harness run - 2026-12-29 11:11:19

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 128, client 2=tick 127 |
| Server authority checks | PASS | 19 passed, 0 failed |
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

## Feature under test - authority check 20: non-owner demolish refused, no refund (T-142)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 11:08:13 (the shared tree also held the other agent's uncommitted key-binding/settings WIP at build time; the committed change is only the check-20 hunk in `Game/Source/LFGameplay/Private/LFAutoTestReporter.cpp` plus docs; a HEAD-based blob was staged so the other agent's reporter WIP stayed out of the commit).
- What changed: `ALFAutoTestReporter::RunAuthoritySelfCheck` gained check 20. It spawns a complete `ALFStructure` 150 cm from the probe pawn and calls `RestoreOwnership("char_foreign_owner_probe", "Foreign Probe", "struct_222_333_444")` (so the id infers a habitat and the owner differs from the pawn's character id). It then calls `TryDemolishTarget` directly on the server path and requires: refusal, actor still valid, and the carried refund resource (`FerriteShard`, `CostResourceId`) unchanged. The probe actor is destroyed afterwards and never enters the persistent world document.
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **19 passed / 0 failed**. Server log shows `authority check 20 pass - non-owner demolish refused in range, structure still standing, no FerriteShard refund (carried 0)` and `authority self-check complete - 19 passed, 0 failed`. The own-structure client-originated demolish wire probe still passes in the same run.
- Not asserted: non-owner demolish arriving through a real client RPC (the check calls the same server function directly; the existing wire probe covers the caller's own probe structure), and any client HUD prompt text.