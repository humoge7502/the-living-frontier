# Multiplayer harness run - 2026-12-30 14:19:16

- Clients launched: **15**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client6.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client7.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client8.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client9.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client10.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client11.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client12.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client13.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client14.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client15.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 15 'Join succeeded' event(s) on the server for 15 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 271, client 2=tick 271, client 3=tick 271, client 4=tick 270, client 5=tick 271, client 6=tick 271, client 7=tick 271, client 8=tick 271, client 9=tick 271, client 10=tick 271, client 11=tick 271, client 12=tick 271, client 13=tick 271, client 14=tick 271, client 15=tick 271 |
| Server authority checks | PASS | 19 passed, 0 failed |
| Client inventory writes refused | PASS | 15 of 15 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |
| Client->server demolish RPC | PASS | demolish probe PASS - client-originated ServerDemolish destroyed the probe structure |
| In-game trade (offer/accept/reload) | PASS | trade check PASS - offer accepted; credits moved and were reloaded into both characters |
| Client->server trade RPC | PASS | trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer |
| Client->server trade accept RPC | PASS | accept wire probe PASS - client-originated ServerAcceptTrade settled the offer |
| Client->server trade cancel RPC | PASS | cancel wire probe PASS - client-originated ServerCancelTrade closed the offer |
| Client->server chat RPC | PASS | chat wire probe PASS - client-originated ServerSay published the marker under the client name |
| Client->client private message RPC | PASS | private message wire probe PASS - client-originated ServerWhisper reached the host chat transcript with the marker |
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

## T-196 notes - 15-client scaling PASS on exe 13:59:24

- Harness: 15 clients, 100 s session, exe 13:59:24 (built from the shared working tree; the spawn-pad/terrain code was committed by the other agent as T-195 e9d051d after the run). Result: **27 PASS / 0 FAIL**; 15/15 Join succeeded, welcomed after 56 s startup wait, client ticks 270-271, server authority **19/0**, discovery self-check **A-G 7/0**, 15/15 client inventory writes refused.
- Gate highlights: RPC probe PASS (ServerInteract at V(-8991.74,-5392.00,98.15) -> LFResourceNode_2147482194, harvests 1 -> 2), In-game trade PASS (offerer 1887 -> 1886, partner 70 -> 71), all trade/chat/private-message wire probes PASS, all panel probes PASS, world event chat PASS. This validates the terrain/spawn-pad fix and the T-186 private-message wire gate at 15 clients.
- This is the latest verified 15-client pass (previous T-179 exe 10:35:21, 26/26). 2-client 27/27 on the same exe (T-194); full Unreal automation 13/13 on exe 13:44:04 (T-192). 25-client not tested (KI-004); dedicated-server target KI-007. No code was changed in this task; docs/evidence only.