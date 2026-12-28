# Reconnect test - 2026-12-28 01:24:39

- Probe identity: `ReconnectProbe1`
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\reconnect_client.log`


| Check | Result | Detail |
|---|---|---|
| Server bound port 7777 | PASS | IpNetDriver listening on port 7777 |
| First client joined with the probe name | FAIL | Join succeeded: ReconnectProbe1 |
| First login created a new character | FAIL | Persistence ready for char_ReconnectProbe1 (new character) |
| First character was saved | FAIL | no Save OK line |
| First client process stopped | PASS | process gone |
| Reconnected client joined again with the same identity | FAIL | Join succeeded count for ReconnectProbe1 = 0 |
| Reconnect loaded the existing character (not a new one) | FAIL | Persistence ready for char_ReconnectProbe1 (loaded seq N) |

**Verdict: 5 check(s) failed - reconnect NOT proven.**
