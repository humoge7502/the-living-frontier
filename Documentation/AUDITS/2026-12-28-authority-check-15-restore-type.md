# Multiplayer harness run - 2026-12-28 23:52:59

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 189, client 2=tick 189 |
| Server authority checks | PASS | 14 passed, 0 failed |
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

## Feature under test - authority check 15: persisted structure type inference (T-103)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-28 23:47:30 (rebuilt after the last source edit).
- What changed: `ALFAutoTestReporter::RunAuthoritySelfCheck` gains check 15. It spawns two throwaway `ALFStructure` actors 5000 cm above the pawn and passes them through the production `RestoreOwnership` path with the ids the world document stores - `structb_123_456_789` (beacon prefix) and `struct_123_456_789` (habitat prefix). It asserts both are construction-complete, the inferred `ELFStructureType` is Beacon / Habitat respectively, `CostAmount` matches `ALFStructure::GetCostForType` (5 / 8), and the owner display name comes back. Both actors are destroyed in the same frame; neither is registered with the settlement registry, so nothing is left in world state.
- Why: the type round-trip is what makes a beacon survive a save/restart without a schema change, and until now nothing exercised the `structb_` id -> Beacon inference.
- Server log from this run: `authority check 15 pass - restored ids infer the right structure type (structb_ -> Beacon, cost 5; struct_ -> Habitat, cost 8).`
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **14 passed / 0 failed**, demolish probe PASS.
- Not asserted: a full save -> restart world reload carrying an actual beacon (the existing build-persist self-check covers the document load/save; this check covers the saved id -> type inference directly). The probe structures are spawned with `AlwaysSpawn` at altitude and destroyed, so they do not test placement or collision.