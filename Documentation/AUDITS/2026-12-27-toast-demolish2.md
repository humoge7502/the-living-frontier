# Multiplayer harness run - 2026-12-27 15:49:54

- Clients launched: **2**
- Session duration: **70s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | FAIL | 1 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | FAIL | client 1=tick 35, client 2=tick 0 |
| Server authority checks | PASS | 7 passed, 0 failed |
| Client inventory writes refused | FAIL | 1 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**
