# Reconnect probe - 2026-12-28 08:12:58

- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\reconnect_client.log`

Join identities seen in order: Krishna-A6D1398545DA, Krishna-73D94B9B421C

| Check | Result | Detail |
|---|---|---|
| Server bound port 7777 | PASS | IpNetDriver listening on port 7777 |
| First client joined | PASS | identity = Krishna-A6D1398545DA |
| First join reached persistence ready | PASS | [2026.12.28-02.43.08:629][154]LogLFGameplay: Persistence ready for char_Krishna-A6D1398545DA (new character) |
| First character saved | PASS | [2026.12.28-02.43.10:504][505]LogLFGameplay: Save OK for char_Krishna-A6D1398545DA: saved seq 1 (applied=yes duplicate=no) |
| Client process gone (disconnect) | PASS | client1 process stopped |
| Reconnected client joined | PASS | identity = Krishna-73D94B9B421C |
| Client identity survives a reconnect | FAIL | Krishna-A6D1398545DA -> Krishna-73D94B9B421C |
| Character state survived the reconnect | FAIL | engine gave the reconnecting client a different identity; it was treated as: [2026.12.28-02.43.25:647][591]LogLFGameplay: Persistence ready for char_Krishna-73D94B9B421C (new character) |

**Verdict: 2 check(s) failed - reconnect NOT proven.**
