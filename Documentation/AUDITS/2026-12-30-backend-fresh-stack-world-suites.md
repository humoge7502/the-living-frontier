# Backend regression on a fresh isolated stack (with --world), 2026-12-30

First full `--world` backend chain run after the Frontier Exchange market (T-181), the market
security probe (T-184), the `lf_health` v7 fix (T-188) and the economy RPC rate limit (T-191).

## Setup

- Fresh disposable compose project `lfci2` from the CI override (`name: lfci2`, alternate ports:
  postgres 127.0.0.1:55452, Nakama API 17549 / realtime 17550 / console 17551; same images
  `postgres:16-alpine` + `heroiclabs/nakama:3.24.0`, module mount `../Backend/nakama` read-only,
  migrations init dir `../Backend/migrations`). Started with
  `docker compose -p lfci2 -f .git/ci_fresh_compose_market.yml --env-file .env up -d --wait` ->
  both containers Healthy (`/healthcheck` 200).
  (The older `.git/ci_fresh_compose.yml` could not be used as-is: its postgres port 55432 is now
  taken by another local project; the copy only changes the ports and project name.)
- Database is brand new (migrations `001_init`, `002_character_persistence` applied at init),
  world document absent, chat archive absent — exactly what the world/event/chat suites require.

## Command and result

```
node Tests/run_backend_suites.mjs --world http://127.0.0.1:17550 defaultkey
```

Exit 0. `TOTAL: 10 suite(s) passed, 0 failed` (log `.git/fresh_stack_world_suites_2026-12-30.log`):

| # | Suite | Checks | Result |
|---|---|---|---|
| 1 | Integration/nakama_persistence_smoke.mjs | 21 | PASS |
| 2 | Integration/nakama_economy_smoke.mjs | 18 | PASS |
| 3 | Integration/nakama_trade_smoke.mjs | 56 | PASS |
| 4 | Integration/nakama_market_smoke.mjs | 61 | PASS |
| 5 | Integration/nakama_characters_smoke.mjs | 22 | PASS |
| 6 | Integration/nakama_missions_smoke.mjs | 11 | PASS |
| 7 | Integration/nakama_world_smoke.mjs | 25 | PASS |
| 8 | Integration/nakama_world_event_smoke.mjs | 15 | PASS |
| 9 | Integration/nakama_chat_smoke.mjs | 19 | PASS |
| 10 | Security/nakama_authorization_probe.mjs | 14 | PASS |
| | **Total** | **262** | **0 failed** |

The dev-stack default run (no `--world`) immediately before/after: 7 suites, **203** checks
(21 + 18 + 56 + 61 + 22 + 11 + 14), 0 failed.

Torn down afterwards with `docker compose -p lfci2 -f .git/ci_fresh_compose_market.yml down -v`
(volume `lfci2_postgres_data` and network removed). The shared dev stack (`livingfrontier`) was
not touched by this run.

## Doc corrections found while recording the run

- The runner header and several documents still listed the trade suite as **43 checks**; the
  suite has 56 checks since T-074/T-153. `Tests/run_backend_suites.mjs` header, `TEST_RESULTS.md`,
  `SECURITY_REPORT.md` and the market audit were corrected (trade 56; default total 203;
  fresh-stack total 262).

## Limits

- Functional backend suites only — no Unreal client, no harness, no load/latency numbers here.
- The fresh stack is on the same machine and images; it validates schema init from
  `Backend/migrations` + module load + every RPC contract on an empty database, not a remote host.
- `Tests/run_backend_suites.mjs --world` remains the CI (`backend-integration` job) command shape;
  the GitHub job itself is still not executed from this environment (BUILD_AND_RUN §6).
