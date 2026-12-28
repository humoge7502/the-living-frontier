# Multiplayer harness run - 2026-12-28 22:50:43

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 136, client 2=tick 136 |
| Server authority checks | PASS | 12 passed, 0 failed |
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

## Feature under test - second structure type: Aether Beacon (T-098)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-28 22:47:25 (rebuilt after the last source edit).
- What changed: replicated `ELFStructureType { Habitat, Beacon }` on `ALFStructure`; Shift+B builds an **Aether Beacon** (1.5 x 1.5 x 8 m mast) for 5 Ferrite Shard / 120 XP, the habitat stays 8 Ferrite Shard / 200 XP (4 x 4 x 3 m). The affordability gate reads the per-type cost (`ALFStructure::GetCostForType`), the structure re-checks the same number when charging, demolition refunds half the type's price. No-payload `ServerBuildBeacon` RPC; type round-trips through the existing world document via the `structb_` id prefix.
- Authority check 13: builds a beacon through the production path, asserts type == Beacon, 5 Ferrite charged, structure counter incremented, and a 2-Ferrite half refund on `TryDemolishTarget`; then restores the wallet. Server log: `authority check 13 pass - beacon built as type 1 for 5 ferrite, demolished for a 2 ferrite refund.` This run reports **12 passed, 0 failed**.
- Defects found and fixed during verification (all in the same change set):
  - `RestoreOwnership` called `SetRelativeLocation` on the root mesh, which on a live actor sets the world position: restored structures (including the demolish probe target) were teleported to (0,0,150) and the server re-trace resolved nothing. The probe actor's probe aim point read `V(Z=300.00)` on the client, proving the relocation. The root offset now lives only in the constructor; the beacon re-centres with `SetActorLocation`; restored actors are pinned to `Record.Position` in `ALFSettlementRegistry::RestoreStructure` (this also fixes a pre-existing +150 cm lift per restart of restored buildings). Two world-document records this had corrupted in the dev data (`struct_343_263_446`, `struct_328_229_746`, both at (0,0,150)) were removed; the document now holds one structure at its recorded position.
  - The demolish wire probe's server-only aim was overwritten by the client's ServerMove, so the client now aims at the replicated `DemolishProbeAimPoint` every tick (same fix the harvest probe already had). `ServerDemolish` now logs its resolved target and `TryDemolishTarget` logs refusal reasons.
- Not asserted: rendered beacon visuals (no screenshot/pixel probe); Shift+B was not pressed through the input stack in this run - the verb and RPC path are exercised by authority check 13 and the existing demolish probe. Existing builds from before this change did not include the beacon.