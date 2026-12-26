# Multiplayer harness run - 2026-12-26 22:27:42

- Clients launched: **5**
- Session duration: **45s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 5 'Join succeeded' event(s) on the server for 5 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 26, client 2=tick 26, client 3=tick 26, client 4=tick 26, client 5=tick 26 |
| Server authority checks | PASS | 2 passed, 0 failed |
| Client inventory writes refused | PASS | 5 of 5 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |

**Verdict: all checks passed.**
