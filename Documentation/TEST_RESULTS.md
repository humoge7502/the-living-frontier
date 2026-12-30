# TEST RESULTS — THE LIVING FRONTIER

Current evidence snapshot (2026-12-30 ~12:00 IST). Test strategy and tooling: [`TESTING.md`](TESTING.md);
commands: [`../BUILD_AND_RUN.md`](../BUILD_AND_RUN.md); per-task evidence: [`TASK_REGISTRY.md`](TASK_REGISTRY.md);
raw reports: [`AUDITS/`](AUDITS/).

## Backend suites — PASS

`node Tests/run_backend_suites.mjs` (local Nakama 3.24.0 + PostgreSQL stack)

| Suite | Checks | Result |
|---|---|---|
| Integration/nakama_persistence_smoke.mjs | 21 | PASS |
| Integration/nakama_economy_smoke.mjs | 18 | PASS |
| Integration/nakama_trade_smoke.mjs | 56 | PASS |
| Integration/nakama_market_smoke.mjs (new 2026-12-30) | 61 | PASS |
| Integration/nakama_guild_smoke.mjs (new 2026-12-30) | 56 | PASS |
| Integration/nakama_characters_smoke.mjs | 22 | PASS |
| Integration/nakama_missions_smoke.mjs | 11 | PASS |
| Security/nakama_authorization_probe.mjs | 22 | PASS |
| **Total** | **267** | **8 suites passed, 0 failed** |

World/chat suites (`nakama_world_smoke` 25, `nakama_world_event_smoke` 15, `nakama_chat_smoke` 19)
are opt-in (`--world`) because they rewrite the shared world/chat documents. Verified on a fresh
isolated disposable stack (`docker compose -p lfci2 -f .git/ci_fresh_compose_market.yml up -d --wait`,
alternate ports, `--env-file .env`, torn down with `down -v`) on 2026-12-30: **11 suites, 326
checks, 0 failed** after the guild mutation rate-limit test landed (T-210, log
`.git/fresh_stack_world_suites_t208_2026-12-30.log`; before it: 11 suites / 323 checks
`.git/fresh_stack_world_suites_guilds_probe_2026-12-30.log`, 11 / 315 before the guild auth-probe
checks, 10 / 262 before guilds).
One earlier fresh-stack attempt the same day failed trade + market at `authenticate` with
`fetch failed` timeouts while a concurrent Unreal build was hammering the machine; the immediate
re-run on a fresh stack passed 11/11, so it is recorded as a machine-load flake, not a backend fault.
NOTE: the trade suite has 56 checks (the old 43-check text was stale).
Market restart survival verified separately: listing created -> `docker compose restart nakama` ->
browse still lists it -> buy succeeds (buyer 30 -> 23 credits, +2 LumenSeed).

## Multiplayer harness (2 client processes + listen host, 100 s) — PASS

Latest: **27/27 gates PASS**, authority **19 passed / 0 failed**, discovery self-check **A-G 7/0**,
exe 11:22:13 (T-182; report `AUDITS/2026-12-30-private-message-tell.md`). Gates cover: client join,
net driver, server->client replication, 19 server authority checks, client inventory write
refusals, interact/demolish/trade/trade-accept/trade-cancel/chat/chat-validation/sprint/private-
message wire probes, settings/quality/main-menu/inventory/map/social/character-sheet/settlement/
HUD-scale/mission/crafting panel probes, world-event chat announcement.

Scaling (functional gates only, one laptop):

| Clients | Result | Build | Evidence |
|---|---|---|---|
| 2 | 27/27 PASS | exe 11:22:13 (T-182) | `AUDITS/2026-12-30-private-message-tell.md` |
| 5 | 26/26 PASS | exe 02:08:03 (T-173) | `AUDITS/2026-12-30-ki042-150s-trade-wait.md` / scaling summary |
| 10 | 26/26 PASS | exe 02:08:03 (T-173) | as above |
| 15 | 26/26 PASS | exe 10:35:21 (T-179) | `AUDITS/2026-12-30-scaling-15client-exe1035.md` |
| 25 | NOT reached (15 of 25 joined; memory KI-004) | exe 07:44:02 | `AUDITS/2026-12-29-twentyfive-client-post-beacon.md` |

## Unreal automation tests — PASS 11/11

`UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"` -> 11 tests, 11 Success
(exe 11:22:13, log `.git/t182_automation_1122.log`): 3 Networking, 1 Client.LookSensitivity,
1 Client.PanelKeyBindings, 1 Missions.ChainContract, Chat mute/who/mute-persistence/tell (5).

## Packaged candidate (`Dist/Windows`, exe 03:12:50 / pak 10:18:57, T-178) — PASS (dev machine)

- Packaged headless `-lfautotest -nullrhi`: authority checks 12-20 pass (**18/0 then 19/0**), world
  restored, build self-check **4/0**, demolish self-check **3/0** (G now passes), discovery **3/0**,
  First Light + Foothold missions completed, Aether Bloom announced/ended, 0 Fatal/Ensure.
- Packaged account E2E `-lfaccounttest`: fresh account -> create pilot -> load seq 1 -> save seq 2,
  RESULT PASS.
- Packaged visual QA `-lfvisualqa`: 5 fresh 640x480 PNGs, exit 0.
- NOTE: the package predates T-179/T-181/T-182 and the in-flight art pass; refresh before release.

## Other scripts

- `world_restart_test.ps1` (structures survive a server restart): PASS (T-029 / KI-020).
- `reconnect_test.ps1` (same identity + state after reconnect): 8/8 PASS (T-042).
- `demolition_restart_test.ps1`: PASS.
- `soak_test.ps1 -Minutes 5 -ClientCount 2`: PASS, 0 fatals, +27.5 MB working set over 292 s
  (`AUDITS/2026-12-28-soak-test.md`).
- `Tests/Performance/nakama_load_test.mjs`: 100 users x 10 realtime RPC = 1000/1000 ok, p50 9.76 ms,
  p95 71.19 ms, p99 140.22 ms (backend control plane only — not a game-client load test).
- Backend load / authorization / soak limits: see `KNOWN_ISSUES.md`, `PERFORMANCE_REPORT.md`.

## Not covered (honest gaps)

- No clean-machine install test, no installer.
- Unreal C++ CI job is disabled (needs a self-hosted Windows runner — BUILD_AND_RUN §6).
- Rendered UI pixels are not asserted (probes call the open/close API and simulated keys; no OCR).
- Real-renderer startup crash (KI-031) is intermittent; no automated repeat-launch stability gate.
- 25+ clients / 100-player claims: not tested, not claimed.
