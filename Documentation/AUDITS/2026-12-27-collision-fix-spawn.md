# Multiplayer harness run - 2026-12-27 21:30:04

- Clients launched: **2**
- Session duration: **45s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 56, client 2=tick 56 |
| Server authority checks | PASS | 7 passed, 0 failed |
| Client inventory writes refused | PASS | 2 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |
| Client->server demolish RPC | PASS | demolish probe PASS - client-originated ServerDemolish destroyed the probe structure |
| In-game trade (offer/accept/reload) | PASS | trade check PASS - offer accepted; credits moved and were reloaded into both characters |
| Client->server trade RPC | FAIL | TRADE WIRE PROBE FAILED - see server log |
| Client->server trade accept RPC | FAIL | accept wire probe never ran (chained after the offer RPC probe) |
| Client->server trade cancel RPC | FAIL | cancel wire probe never ran (chained after the accept RPC probe) |
| Client->server chat RPC | FAIL | chat wire probe never ran (chained after the cancel RPC probe) |
| Chat validation refusals | FAIL | refusal self-check never ran (called at the start of the chat probe) |

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**
