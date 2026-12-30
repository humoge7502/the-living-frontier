# TEST RESULTS — THE LIVING FRONTIER

Current evidence snapshot (2026-12-31 ~00:40 IST). Test strategy and tooling: [`TESTING.md`](TESTING.md);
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

Latest: **27/27 gates PASS** on the current exe **23:01:23** - packaged headless (T-228,
`.git/harness_pkg228.md`), packaged rendered (T-229, `.git/harness_pkg228_rendered.md`),
dev rendered (T-227, `.git/harness_r139_rendered.md`); authority **19/0**. Earlier 2-client
evidence: exe 20:51:57 (T-221, host auth failing at startup and recovered by the T-216 retry),
exe 13:59:24 (T-194/T-200). Gates cover: client join,
net driver, server->client replication, 19 server authority checks, client inventory write
refusals, interact/demolish/trade/trade-accept/trade-cancel/chat/chat-validation/sprint/private-
message wire probes, settings/quality/main-menu/inventory/map/social/character-sheet/settlement/
HUD-scale/mission/crafting panel probes, world-event chat announcement.

Scaling (functional gates only, one laptop):

| Clients | Result | Build | Evidence |
|---|---|---|---|
| 2 | 27/27 PASS | exe 23:01:23 (T-228 headless / T-229 rendered) | `.git/harness_pkg228.md`, `.git/harness_pkg228_rendered.md` |
| 5 | 26/26 PASS | exe 02:08:03 (T-173) | `AUDITS/2026-12-30-ki042-150s-trade-wait.md` / scaling summary |
| 10 | 26/26 PASS | exe 02:08:03 (T-173) | as above |
| 15 | 27/27 PASS | exe 13:59:24 (T-196) | 15-client scaling revalidation (T-196; in `.git/` harness logs) |
| 25 | NOT reached (15 of 25 joined; memory KI-004) | exe 07:44:02 | `AUDITS/2026-12-29-twentyfive-client-post-beacon.md` |

## Unreal automation tests — PASS 15/15

`UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"` -> **15 tests, 15 Success**
(exe 23:01:23, log `.git/automation_inputstyle.log`, 23:03:59): Chat mute/who/mute-persistence/tell/
reply/transcript-filter (6), Client LookSensitivity + PanelKeyBindings (2), Missions ChainContract (1),
Networking NakamaDocumentRoundTrip/LoadVerdictParsing/SaveVerdictParsing (3), GuildWidgetHelpers,
MarketWidgetHelpers, PrivateMessageToast (3).

## Packaged candidate (`Dist/Windows`, exe 23:01:23 / pak 23:39:31, T-228) — PASS (dev machine)

- Packaged headless `-lfautotest -nullrhi` (`.git/pkg228_headless.log`): authority **18/0 then 19/0**,
  build **4/0** (seq 2561), demolish **3/0**, discovery **3/0**, First Light + Foothold, Aether Bloom,
  **0 fatal/ensure**. Packaged account E2E: `pkg228-49b728df36@...` -> `char_b77967c74de3`, seq 1->2,
  **RESULT PASS** (`.git/pkg228_account.log`).
- Packaged visual QA `-lfvisualqa`: **19 shots** 1280x720 16:9 (world 01-05, HUD 06, inventory 07,
  map/crafting/social/character sheet/settlement/mission/settings/trade/chat/main menu/guild/market
  08-19), exit 0, non-degenerate stats (`.git/pkg228_visualqa.log`, T-228).
- **Packaged 2-client harness**: headless **27/27** (T-228, `.git/harness_pkg228.md`) and rendered
  **27/27** (T-229, `.git/harness_pkg228_rendered.md`, HUD ticks in all three logs, packaged
  frame-time windows, 0-1 frames >33 ms).
- Clean-path copy test (T-231): the package copied outside the repo runs headless 19/0 and account
  E2E PASS with 0 repo-path references.
- Packaged auth-failure scenario not run (retry verified on the dev exe, T-221); no installer or
  clean-OS install test.

## Other scripts

- `world_restart_test.ps1` (structures survive a server restart): PASS (T-029 / KI-020).
- `reconnect_test.ps1` (same identity + state after reconnect): 8/8 PASS (T-042).
- `demolition_restart_test.ps1`: PASS.
- `soak_test.ps1 -Minutes 5 -ClientCount 2`: PASS on exe 23:01:23 (T-230, 2026-12-31): 0 fatal/ensure,
  working set 1072.6 -> 1065.3 MB (-7.3 MB) over 298 s (`.git/soak_r140.md`); earlier 2026-12-28 run:
  PASS, 0 fatals, +27.5 MB working set over 292 s (`AUDITS/2026-12-28-soak-test.md`).
- `Tests/Performance/nakama_load_test.mjs`: 100 users x 10 realtime RPC = 1000/1000 ok, p50 9.76 ms,
  p95 71.19 ms, p99 140.22 ms (backend control plane only — not a game-client load test).
- Backend load / authorization / soak limits: see `KNOWN_ISSUES.md`, `PERFORMANCE_REPORT.md`.

## Not covered (honest gaps)

- No clean-machine install test, no installer.
- Unreal C++ CI job is disabled (needs a self-hosted Windows runner — BUILD_AND_RUN §6).
- Rendered UI pixels are not asserted (probes call the open/close API and simulated keys; no OCR).
- Real-renderer startup crash (KI-031) is intermittent; no automated repeat-launch stability gate.
- 25+ clients / 100-player claims: not tested, not claimed.
