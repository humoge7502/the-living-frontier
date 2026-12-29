# Multiplayer harness run - 2026-12-29 23:16:47

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 126, client 2=tick 126 |
| Server authority checks | PASS | 19 passed, 0 failed |
| Client inventory writes refused | PASS | 2 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |
| Client->server demolish RPC | PASS | demolish probe PASS - client-originated ServerDemolish destroyed the probe structure |
| In-game trade (offer/accept/reload) | FAIL | TRADE CHECK FAILED - see server log |
| Client->server trade RPC | FAIL | trade wire probe never armed (chained after the end-to-end trade check) |
| Client->server trade accept RPC | FAIL | accept wire probe never ran (chained after the offer RPC probe) |
| Client->server trade cancel RPC | FAIL | cancel wire probe never ran (chained after the accept RPC probe) |
| Client->server chat RPC | FAIL | chat wire probe never ran (chained after the cancel RPC probe) |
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

## HUD last-contract change - run 1 failed the In-game trade gate because of a mission reward race (T-167)

- Build: Win64 exe 23:13:35. This run had 7 gate failures: `In-game trade (offer/accept/reload)` failed and six following gates (trade RPC, accept, cancel, chat RPC, chat validation, sprint) never ran. Authority was **19/0** and discovery self-check **A-G 7/0** still passed; HUD scale PASS.
- Server evidence: `trade check armed - offerer ... (1796 credits) offers 1 to partner ... (45 credits)`; `Trade accepted ... gave 1, received 0`; failure line `TRADE CHECK FAILED - status 'accepted', offerer credits 1795 (was 1796), partner credits 71 (was 45)`. Offerer -1 is correct; partner +26 = +1 trade +25 First Light mission reward, which completed during the check. The trade itself settled correctly.
- This is the test race recorded as KI-040 (open), not a HUD or trade regression. An immediate rerun on the same exe passed 26/26 (`2026-12-29-hud-last-contract-2.md`).