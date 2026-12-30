# Multiplayer harness run - 2026-12-30 10:48:04

- Clients launched: **15**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client6.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client7.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client8.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client9.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client10.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client11.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client12.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client13.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client14.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client15.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 15 'Join succeeded' event(s) on the server for 15 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 203, client 2=tick 202, client 3=tick 201, client 4=tick 202, client 5=tick 201, client 6=tick 203, client 7=tick 203, client 8=tick 203, client 9=tick 203, client 10=tick 203, client 11=tick 202, client 12=tick 202, client 13=tick 203, client 14=tick 203, client 15=tick 203 |
| Server authority checks | PASS | 19 passed, 0 failed |
| Client inventory writes refused | PASS | 15 of 15 client(s) reported a refused write |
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

## Scaling re-validation - 15 real clients on exe 10:35:21, KI-042 fixed (T-179)

- 15-client 100 s harness, listen server on 7777: **26/26 gates PASS**, 15 Join succeeded events for 15 clients, 15/15 welcomed after 42 s startup wait, client ticks **201-203**, authority **19 passed / 0 failed**, 15/15 client inventory writes refused, discovery self-check **A-G 7/0**, In-game trade PASS (`offerer credits 1843 -> 1842, partner 70 -> 71`).
- The earlier 15-client attempt on exe 03:12:50 failed the trade gate because `ArmTradeSelfCheck` waited only 20 s and found 0 players with ready saved persistence during the slow startup (KI-042, T-177). Raising that wait to 150 s in `LFAutoTestReporter.cpp` (+4/-1) fixed it; this run reached the trade check and passed all gates.
- Not asserted: >15 clients (25-client blocked by KI-004 on the 24 GB machine), dedicated-server target (KI-007).