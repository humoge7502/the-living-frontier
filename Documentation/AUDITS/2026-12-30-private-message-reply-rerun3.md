# Multiplayer harness run - 2026-12-30 13:01:17

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 137, client 2=tick 136 |
| Server authority checks | PASS | 19 passed, 0 failed |
| Client inventory writes refused | PASS | 2 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | FAIL | RPC PROBE FAILED - probe armed but no harvest arrived |
| Client->server demolish RPC | FAIL | demolish probe never armed (chained after the harvest RPC probe) |
| In-game trade (offer/accept/reload) | FAIL | trade check never ran (needs two connected players with ready persistence) |
| Client->server trade RPC | FAIL | trade wire probe never armed (chained after the end-to-end trade check) |
| Client->server trade accept RPC | FAIL | accept wire probe never ran (chained after the offer RPC probe) |
| Client->server trade cancel RPC | FAIL | cancel wire probe never ran (chained after the accept RPC probe) |
| Client->server chat RPC | FAIL | chat wire probe never ran (chained after the cancel RPC probe) |
| Client->client private message RPC | FAIL | private message probe never ran (chained after the public chat RPC probe) |
| Chat validation refusals | FAIL | refusal self-check never ran (called at the start of the chat probe) |
| Client->server sprint RPC | FAIL | sprint wire probe never ran (chained after the chat wire probe) |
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

---

T-189 run 4: same 17/27 RPC-probe failure on the rebuilt exe 12:57:57; server log shows the pawn at Z -2190.15 then -826.59/-4.75/-1615.53, still falling through the terrain WIP. See 2026-12-30-private-message-reply.md (T-189 run 4 notes).
