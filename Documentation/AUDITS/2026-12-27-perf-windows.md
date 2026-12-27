# Multiplayer harness run - 2026-12-27 17:30:17

- Clients launched: **2**
- Session duration: **70s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 16, client 2=tick 16 |
| Server authority checks | PASS | 7 passed, 0 failed |
| Client inventory writes refused | PASS | 2 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | FAIL | probe never armed (no remote client pawn was ever seen in range) |
| Client->server demolish RPC | FAIL | demolish probe never armed (chained after the harvest RPC probe) |

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**
