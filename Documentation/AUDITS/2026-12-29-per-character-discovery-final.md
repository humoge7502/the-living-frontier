# Per-character discovery fix and self-check D (T-146)

Date: 2026-12-29
Build: Win64 Development `LivingFrontier.exe` 12:02:44, project tree after the other agent's committed panel-key/trade work and my discovery change `1e11211`.

## What changed

- `ALFDiscoverySite::Discover` no longer early-returns just because the world-level `bDiscovered` flag is set. `bDiscovered` now only drives the shared world-known visual and the first-chart pulse. The per-character journal (`ALivingFrontierCharacter::RecordDiscovery`) remains the gate, so each character can chart a site once and is paid XP/credits once.
- Header comments in `LFDiscoverySite.h` updated to describe per-character rewards.
- Discovery self-check D added in `ALFAutoTestReporter::RunDiscoverySelfCheck`: after the first fresh character charts a site, a second connected fresh character scans the same already-known site and must record it and be paid once (journal 0 -> 1, credits 0 -> 40 in the observed run).

## Verification runs on exe 12:02:44

| Run | Harness | Discovery self-check | Raw report |
|---|---|---|---|
| A | 26/26 gates PASS, authority 19 passed / 0 failed, trade accept/cancel PASS | A/B/C pass, D skipped - "no second connected character with an empty journal" (join-timing race; D needs two fresh clients present before the check fires) | `2026-12-29-per-character-discovery-verified.md` |
| B | 21/26 gates - trade accept wire probe failed, 4 chained gates did not run; authority 19 passed / 0 failed | A-D all pass, 4/0 - `discovery check D pass ... journal 0 -> 1, credits 0 -> 40` | `2026-12-29-per-character-discovery-verified2.md` |

Earlier run on exe 11:28:30 (shared tree with the other agent's then-uncommitted trade/persistence WIP) also had discovery 4/0 with D pass, authority 19/0, but 21/26 gates due the same trade accept wire probe failure: `2026-12-29-per-character-discovery.md`.

## Honest conclusion

- The per-character discovery behavior is verified by check D passing (4/0) on the current exe; authority remained 19/0.
- Run A on the same exe passed all 26 harness gates but did not execute check D because the second fresh client was not present when the self-check fired. There is no single run that contains both a full 26/26 gate pass and a D pass.
- The intermittent trade-accept wire probe failure recurred in Run B (KI-035): the preceding request-trade probe left a trade pending, the accept probe's offerer was refused with "A trade is already in progress", and the cancel/chat/chat-validation/sprint gates were chained off and did not run. Discovery code does not touch trading. A clean detached worktree at HEAD plus only this discovery diff compiled (exe 11:48:00) but could not launch because the worktree's staging lacked the engine default material; that route produced no runtime result.
- Not asserted: check D through a client-originated `ServerScan` RPC (the check calls `TryScanTarget` on the second client pawn server-side); rendered UI text; a dedicated-server build.