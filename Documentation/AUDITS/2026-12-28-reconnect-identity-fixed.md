# Reconnect probe - 2026-12-28 08:40:14

- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\reconnect_client.log`

Join identities seen in order: Pilot-7050E826, Pilot-7050E826

| Check | Result | Detail |
|---|---|---|
| Server bound port 7777 | PASS | IpNetDriver listening on port 7777 |
| First client joined | PASS | identity = Pilot-7050E826 |
| First join reached persistence ready | PASS | [2026.12.28-03.10.29:881][ 17]LogLFGameplay: Persistence ready for char_Pilot-7050E826 (new character) |
| First character saved | PASS | [2026.12.28-03.10.31:719][ 93]LogLFGameplay: Save OK for char_Pilot-7050E826: saved seq 1 (applied=yes duplicate=no) |
| Client process gone (disconnect) | PASS | client1 process stopped |
| Reconnected client joined | PASS | identity = Pilot-7050E826 |
| Client identity survives a reconnect | PASS | Pilot-7050E826 -> Pilot-7050E826 |
| Reconnect loaded the existing character | PASS | [2026.12.28-03.10.48:561][592]LogLFGameplay: Persistence ready for char_Pilot-7050E826 (loaded seq 3) |

**Verdict: reconnect restores the same character - PASS.**

## Notes and limits

- Run against the Win64 game exe rebuilt 2026-12-28 08:35:22 containing the persistent
  `ULFLocalPlayer` identity (`LocalPlayerClassName=/Script/LFGameplay.LFLocalPlayer`); that
  source change was still uncommitted at the time of the run.
- The listen-server host and the client both read the same per-installation `Pilot-7050E826`
  identity, so the host's own `Persistence ready ... (new character)` line (03.10.29.881)
  precedes the client's first join (03.10.33.081). The first-login checks therefore may have
  matched the host's line. The load-bearing evidence is: both `Join succeeded` lines name
  `Pilot-7050E826`, and the `Persistence ready ... (loaded seq 3)` line (03.10.48.561) follows
  the second join.
- Not asserted: equality of inventory / progression content across the reconnect (only that the
  same character id was loaded), save ordering, or reconnection after a server-side timeout.
- Subsequent harness/test changes add `-lfephemeralidentity` so local test processes get unique
  identities instead of sharing the stored one.
