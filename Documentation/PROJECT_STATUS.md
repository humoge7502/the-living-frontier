# PROJECT STATUS — THE LIVING FRONTIER

**This file is an index.** The living, continuously updated status is
[`../CURRENT_STATUS.md`](../CURRENT_STATUS.md) (newest snapshots are appended at the bottom); the task
ledger with per-task evidence is [`TASK_REGISTRY.md`](TASK_REGISTRY.md); open defects are
[`KNOWN_ISSUES.md`](KNOWN_ISSUES.md); release gates are [`RELEASE_CHECKLIST.md`](RELEASE_CHECKLIST.md).

## Snapshot (2026-12-30, ~12:00 IST)

- **Stage:** single-region (Landing Basin) vertical slice, verified listen-server multiplayer
  (2/5/10/15 real client processes), persistent character/world state, economy + trade + Frontier
  Exchange market backend, missions, world events, discovery, text-driven C++ UMG interface.
- **Release verdict:** **NOT RELEASE-READY** (see `RELEASE_CHECKLIST.md`). Main gaps: production art
  quality / animation (KI-011), dedicated-server target (KI-007, external — definitive evidence
  `AUDITS/2026-12-30-ki007-dedicated-server-definitive.md`), intermittent real-renderer startup
  crash (KI-031), social systems beyond chat/trade/market backend, clean-machine install test.
- **Latest verified evidence (2026-12-30):**
  - Backend suites: `node Tests/run_backend_suites.mjs` -> **7 suites, 181 checks, 0 failed**
    (includes new `nakama_market_smoke.mjs` 58/58).
  - 2-client 100 s harness: **27/27 gates**, authority **19 passed / 0 failed**, discovery A-G 7/0
    (exe 11:22:13, T-182).
  - 15-client 100 s harness: **26/26 gates**, authority 19/0, discovery A-G 7/0 (exe 10:35:21, T-179);
    5/10-client last passed on exe 02:08:03 (T-173); 25-client not reached on 24 GB (KI-004).
  - Unreal automation: **11/11** (exe 11:22:13, T-182).
  - Packaged Windows candidate: `Dist/Windows` refreshed 2026-12-30 (exe 03:12:50, pak 10:18:57,
    T-178) — packaged headless authority 18/0 then 19/0, build 4/0, demolish 3/0, discovery 3/0,
    account E2E PASS, 5 visual QA shots. Needs a refresh after T-179/T-181/T-182 and the art pass.
- **Art:** authored Blender meshes + synthesized audio are in the cooked build; a visual/lighting/
  texture pass is in progress (sky atmosphere, terrain, materials, HUD feedback). Visual QA
  screenshots show the previous state was a flat blockout look (black sky, flat green ground).

## Where to look

| Question | File |
|---|---|
| What works / what changed last | `../CURRENT_STATUS.md`, `../CHANGELOG.md` |
| Every task and its evidence | `TASK_REGISTRY.md` |
| Open bugs / limits | `KNOWN_ISSUES.md` |
| Release gates | `RELEASE_CHECKLIST.md` |
| How to build / run / test | `../BUILD_AND_RUN.md` |
| Tests and results | `TEST_RESULTS.md`, `TESTING.md` |
| Performance | `PERFORMANCE_REPORT.md`, `PERFORMANCE.md` |
| Security | `SECURITY_REPORT.md`, `SECURITY.md` |
| Assets / licences | `ASSET_LICENSES.md`, `ASSET_LICENCES.md` |
