# Multiplayer harness run - 2026-12-30 10:18:39

- Clients launched: **15**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client6.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client7.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client8.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client9.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client10.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client11.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client12.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client13.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client14.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client15.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | FAIL | 0 'Join succeeded' event(s) on the server for 15 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | FAIL | client 1=tick 0, client 2=tick 0, client 3=tick 0, client 4=tick 0, client 5=tick 0, client 6=tick 0, client 7=tick 0, client 8=tick 0, client 9=tick 0, client 10=tick 0, client 11=tick 0, client 12=tick 0, client 13=tick 0, client 14=tick 0, client 15=tick 0 |
| Server authority checks | FAIL | 0 passed, 0 failed |
| Client inventory writes refused | FAIL | 0 of 15 client(s) reported a refused write |
| Client->server RPC (KI-008) | FAIL | probe never armed (no remote client pawn was ever seen in range) |
| Client->server demolish RPC | FAIL | demolish probe never armed (chained after the harvest RPC probe) |
| In-game trade (offer/accept/reload) | FAIL | trade check never ran (needs two connected players with ready persistence) |
| Client->server trade RPC | FAIL | trade wire probe never armed (chained after the end-to-end trade check) |
| Client->server trade accept RPC | FAIL | accept wire probe never ran (chained after the offer RPC probe) |
| Client->server trade cancel RPC | FAIL | cancel wire probe never ran (chained after the accept RPC probe) |
| Client->server chat RPC | FAIL | chat wire probe never ran (chained after the cancel RPC probe) |
| Chat validation refusals | FAIL | refusal self-check never ran (called at the start of the chat probe) |
| Client->server sprint RPC | FAIL | sprint wire probe never ran (chained after the chat wire probe) |
| Settings panel (Escape open/close) | FAIL | settings probe did not report (client logs missing or probe not reached) |
| Settings quality preset applied | FAIL | settings quality probe did not report |
| Main menu open/close | FAIL | main menu probe did not report |
| Inventory panel open/close | FAIL | inventory probe did not report |
| Map panel open/close | FAIL | map probe did not report |
| Social panel open/close | FAIL | social probe did not report |
| Character sheet open/close | FAIL | character sheet probe did not report |
| Settlement panel open/close | FAIL | settlement probe did not report |
| HUD scale accessibility | FAIL | hud scale probe did not report |
| Mission panel open/close | FAIL | mission probe did not report |
| Crafting panel open/close | FAIL | crafting probe did not report |
| World event chat announcement | FAIL | no FRONTIER world-event line found in the chat relay log |

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**
