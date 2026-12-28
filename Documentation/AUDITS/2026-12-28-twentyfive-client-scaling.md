# Multiplayer harness run - 2026-12-28 20:30:42

- Clients launched: **25**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client6.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client7.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client8.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client9.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client10.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client11.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client12.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client13.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client14.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client15.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client16.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client17.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client18.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client19.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client20.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client21.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client22.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client23.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client24.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client25.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | FAIL | 15 'Join succeeded' event(s) on the server for 25 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | FAIL | client 1=tick 835, client 2=tick 835, client 3=tick 835, client 4=tick 836, client 5=tick 835, client 6=tick 837, client 7=tick 836, client 8=tick 835, client 9=tick 837, client 10=tick 837, client 11=tick 838, client 12=tick 837, client 13=tick 837, client 14=tick 838, client 15=tick 838, client 16=tick 0, client 17=tick 0, client 18=tick 0, client 19=tick 0, client 20=tick 0, client 21=tick 0, client 22=tick 0, client 23=tick 0, client 24=tick 0, client 25=tick 0 |
| Server authority checks | PASS | 11 passed, 0 failed |
| Client inventory writes refused | FAIL | 15 of 25 client(s) reported a refused write |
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

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**
