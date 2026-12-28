# Reconnect probe - 2026-12-28 08:42:58

- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\reconnect_client.log`

Join identities seen in order: Pilot-7050E826, Pilot-7050E826

| Check | Result | Detail |
|---|---|---|
| Server bound port 7777 | PASS | IpNetDriver listening on port 7777 |
| First client joined | PASS | identity = Pilot-7050E826 |
| First join reached persistence ready | PASS | [2026.12.28-03.13.15:526][ 25]LogLFGameplay: Persistence ready for char_Pilot-7050E826 (loaded seq 3) |
| First character saved | PASS | [2026.12.28-03.13.23:148][358]LogLFGameplay: Save OK for char_Pilot-7050E826: saved seq 4 (applied=yes duplicate=no) |
| Client process gone (disconnect) | PASS | client1 process stopped |
| Reconnected client joined | PASS | identity = Pilot-7050E826 |
| Client identity survives a reconnect | PASS | Pilot-7050E826 -> Pilot-7050E826 |
| Reconnect loaded the existing character | PASS | [2026.12.28-03.13.46:949][839]LogLFGameplay: Persistence ready for char_Pilot-7050E826 (loaded seq 7) |

**Verdict: reconnect restores the same character - PASS.**
