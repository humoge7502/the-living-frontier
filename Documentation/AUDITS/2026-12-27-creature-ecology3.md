# Multiplayer harness run - 2026-12-27 23:45:37

- Clients launched: **2**
- Session duration: **70s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | FAIL | 1 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | FAIL | client 1=tick 85, client 2=tick 0 |
| Server authority checks | PASS | 7 passed, 0 failed |
| Client inventory writes refused | FAIL | 1 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |
| Client->server demolish RPC | PASS | demolish probe PASS - client-originated ServerDemolish destroyed the probe structure |
| In-game trade (offer/accept/reload) | PASS | trade check PASS - offer accepted; credits moved and were reloaded into both characters |
| Client->server trade RPC | PASS | trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer |
| Client->server trade accept RPC | FAIL | accept wire probe never ran (chained after the offer RPC probe) |
| Client->server trade cancel RPC | FAIL | cancel wire probe never ran (chained after the accept RPC probe) |
| Client->server chat RPC | FAIL | chat wire probe never ran (chained after the cancel RPC probe) |
| Chat validation refusals | FAIL | refusal self-check never ran (called at the start of the chat probe) |
| Client->server sprint RPC | FAIL | sprint wire probe never ran (chained after the chat wire probe) |
| Settings panel (Escape open/close) | PASS | settings probe PASS - Escape handler opened and closed the panel on both clients |
| Settings quality preset applied | PASS | settings quality probe PASS - preset 1 applied and engine scalability level changed |

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**
