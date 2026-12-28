# 2026-12-28 - Backend suites in CI: ephemeral Nakama + Postgres, one-command runner (T-056)

## Problem

`.github/workflows/ci.yml` only validated compose config, generated the Claude ecosystem and
scanned for secret patterns. No actual backend test ran in CI, so a regression in
`Backend/nakama/index.js`, the migrations or the integration/security expectations would pass
CI silently (the Unreal job is disabled: `if: false`, no engine on hosted runners).

## What was added

- `Tests/run_backend_suites.mjs` - one Node command running the backend suites sequentially and
  aggregating their exit codes:
  - default (safe on a shared dev stack): `Integration/nakama_persistence_smoke.mjs` (21 checks),
    `nakama_economy_smoke.mjs` (18), `nakama_trade_smoke.mjs` (43),
    `nakama_characters_smoke.mjs` (22), `Security/nakama_authorization_probe.mjs` (8) = **112 checks**;
  - `--world` additionally runs `Integration/nakama_world_smoke.mjs` (25 checks) = **137 checks**.
    The world suite asserts a fresh, absent world document and rewrites it, so it is opt-in and
    meant for a fresh/disposable stack (CI, or after a backup).
  - remaining arguments (`[base_url] [server_key]`) are passed through to every suite.
- `.github/workflows/ci.yml` - new `backend-integration` job (ubuntu-latest, Node 22 via
  `actions/setup-node@v4`):
  1. `cp .env.example .env` (dev placeholders only, no real secrets; same as the existing config job)
  2. `docker compose up -d --wait` then `docker compose ps`
  3. `node Tests/run_backend_suites.mjs --world`
  4. on failure, `docker compose logs --tail=120 nakama`
  5. always: `docker compose down -v` (ephemeral volume)
- `README.md` - a short "Backend tests" subsection under Quick start.

## Verification (executed locally; the GitHub job itself was not run from here)

1. **Runner on the existing dev stack** (`node Tests/run_backend_suites.mjs`, no `--world`):
   `TOTAL: 5 suite(s) passed, 0 failed`, exit 0 - persistence, economy, trade, characters and the
   authorization probe all PASS. It only creates throwaway accounts, so the shared world document is
   untouched.
2. **Fresh isolated stack, same steps as the CI job** - compose project `lfci` on alternate ports
   (Nakama 17350, Postgres 55432) and a brand-new Postgres volume, bind-mounting the same
   `Backend/nakama` and `Backend/migrations` from the working tree:

   ```
   docker compose -p lfci -f .git/ci_fresh_compose.yml --env-file .git/ci_fresh.env up -d --wait
   # lfci-nakama-1 Up (healthy) 127.0.0.1:17350->7350/tcp, lfci-postgres-1 Up (healthy)
   # GET http://127.0.0.1:17350/healthcheck -> 200
   node Tests/run_backend_suites.mjs --world http://127.0.0.1:17350 defaultkey
   ```

   Result: **`TOTAL: 6 suite(s) passed, 0 failed`** - persistence 21/21, economy 18/18, trade 43/43,
   characters 22/22, world 25/25 (including "the world document starts absent - a fresh world
   reports found=false"), authorization probe 8/8. The fresh world started empty and the world
   suite's save/load/settlement checks passed on it. Then
   `docker compose -p lfci ... down -v` removed the containers, network and volume; the shared dev
   stack was never stopped or migrated by this test.

## Limits

- The GitHub Actions job has not been executed on GitHub from this environment; it is validated by
  running the exact commands locally against a fresh compose stack. The YAML was checked by
  inspection for indentation and tabs (no YAML parser is installed locally).
- The local runs used Node 26; CI pins Node 22 (the suites use only `fetch` and the global
  `WebSocket`, both available in Node 22).
- The job is backend-only: the Unreal build/harness still runs only locally (self-hosted job stays
  `if: false`). No C++ or packaging check is added by this change.
- Hosted-runner minutes (ubuntu-latest, ~1 minute per push/PR) count against the repository's free
  GitHub Actions allowance; no paid service is introduced.
