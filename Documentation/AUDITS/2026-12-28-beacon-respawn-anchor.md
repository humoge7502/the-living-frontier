# Multiplayer harness run - 2026-12-28 23:18:24

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 138, client 2=tick 139 |
| Server authority checks | PASS | 13 passed, 0 failed |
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

## Feature under test - Aether Beacon respawn anchor (T-099)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-28 23:15:16 (rebuilt after the last source edit).
- What changed: on death `ALivingFrontierCharacter::DieAndRespawn` now picks the nearest `ALFStructure` that is construction-complete, is an `ELFStructureType::Beacon`, and is owned by this character's stable id. The pawn respawns 180 cm to the side of the mast (clear of the 150 cm-wide collider) at a ground-traced height beside the beacon's base (actor location - 400 cm; the mast is 800 cm and centred on the actor). No owned beacon -> the basin spawn (0,0,150) remains the fallback. Respawn stays non-punitive (full health, no item loss). No new replicated state.
- Authority check 14: builds a beacon through `TryBuildAtType`, teleports the pawn to (5000,5000,400), kills it with `TakeDamage(100000)`, asserts the respawn is within 500 cm of the beacon, more than 1000 cm from the death spot, and at full health; then demolishes the anchor through `TryDemolishTarget` and restores the wallet. Server log from this run:
  - `LF LivingFrontierCharacter_2147482358 died at V(X=5000.00, Y=5000.00, Z=400.00) and respawned at its Aether Beacon 'structb_328_229_550' at V(X=224.42, Y=376.88, Z=248.00) (health 890)`
  - `authority check 14 pass - respawned 180 cm from the Aether Beacon instead of the far death spot (health 890)`
  - `authority self-check complete - 13 passed, 0 failed`
- Not asserted: on-screen respawn feedback (none was added); that a *client* dies and respawns through its own pawn (the path runs on the server's own character here); terrain edge cases (the ground trace beside the mast). The fallback to the basin spawn with no beacon is covered indirectly by authority check 5, which still passes when no owned beacon exists.