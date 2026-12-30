# OPERATIONS — THE LIVING FRONTIER

Status: **development/local only**. No production deployment, monitoring stack or funded infrastructure
exists. Everything below has been run on this workstation; it is not a claim of a live service.

## Local stack

```
docker compose up -d postgres nakama      # Nakama + PostgreSQL from Backend/migrations
docker compose ps                         # wait for livingfrontier-nakama-1 healthy
node --check Backend/nakama/index.js     # module syntax check before restarting
docker compose restart nakama            # reloads Backend/nakama/index.js (bind-mounted module)
```
- Nakama API: `http://127.0.0.1:7350` (server key from `.env`); console on the port mapped in `docker-compose.yml`.
- Module mount: `./Backend/nakama:/nakama/data/modules:ro`. `.env` holds dev credentials and is not committed.
- Data: Nakama storage collections in PostgreSQL — `lf_character`, `lf_trade`, `lf_transfer`, `lf_world`,
  `lf_chat` (chat archive, added 2026-12-28), audit table `lf_audit_log` (migrations under `Backend/migrations`).

## Health, logs and evidence

- `lf_health` RPC answers the backend health probe; `docker inspect --format '{{.State.Health.Status}}' livingfrontier-nakama-1` must read `healthy`.
- Game logs: `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs/` — `LivingFrontier.log` (server), `client1.log`, `client2.log`, … (`-abslog` is redirected here by the engine).
- Structured `UE_LOG` tags used by operators: `LF WorldEvent:`, `LF Chat:`, `LF Trade:`, `LF Build:`, `LF Persistence`/`Save OK`/`Save rejected`, `Restored <characterId>`, `Reloaded <characterId> after trade`.
- Server-side audit rows: `lf_audit_log` (best effort; a failed audit insert never fails a committed write).
- Not implemented: metrics endpoint/dashboard, tracing, alerting, crash-reporting service, log shipping, uptime checks beyond the compose healthcheck.

## Routine checks (run before every commit / release candidate)

```
Build.bat LivingFrontier Win64 Development -Project="Game/LivingFrontier.uproject" -WaitMutex
node Tests/run_backend_suites.mjs            # 6 suites / 136 checks at 2026-12-28 (add --world for the world suite on a fresh stack)
powershell -File Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -ReportPath Documentation/AUDITS/<name>.md
```
The harness stops stale game processes, starts a listen server on 7777 and 2 real clients, and grades 26 gates from
server/client logs (baseline 2026-12-30: latest passing 2-client harness 27/27 gates PASS, authority 19/0, discovery A-G 7/0 on exe 11:22:13 - T-182; exe 12:09:48 T-186 2-client run failed 17/27 at RPC probe (no harvest) before chat gates with concurrent world/HUD WIP - not cleared; 15-client last pass exe 10:35:21 - T-179; 5-/10-client last exe 02:08:03 - T-173; automation 12/12 on exe 12:09:48). Other scripts: `Tools/build-tools/package_windows.ps1`
(package to `Dist/Windows`), `reconnect_test.ps1`, `world_restart_test.ps1`, `demolition_restart_test.ps1`.

## Backups and restore

- Backup: `docker compose exec -T postgres pg_dump -U livingfrontier -d nakama > nakama-backup.sql` (adjust user/db to `.env`).
- Restore: `docker compose exec -T postgres psql -U livingfrontier -d nakama < nakama-backup.sql` (stop Nakama first to avoid in-flight writes).
- Recovery has been exercised for committed player/world data via Nakama restarts (persistence smoke suites, world-event restart test, reconnect test).
- **Same-host dump/restore drill performed 2026-12-30** (`Documentation/AUDITS/2026-12-30-backup-restore-drill.md`): `pg_dump` of `nakama` (1.8 MB, 17 tables) restored into a fresh database with 0 errors; row counts (storage 1754, lf_character 912, lf_market 17, lf_trade 807, lf_world 1, lf_chat 1, audit 3582, users 1063) and world/chat document md5s matched the source exactly; a throwaway Nakama container pointed at the restored DB served `lf_load_world` (seq 2317, 8 structures, 9 settlements), `lf_health` and `lf_market_browse` (1 open listing with escrow intact). The drill also caught `lf_health` still reporting version 6 (fixed to 7 + market fields). **Still open:** an off-host backup copy and a restore on a clean machine.
- The shared world document (`lf_world` / `world_main`) and the character rows must be backed up together: a restored world without the structure owners still resolves owners by character id.

## Incident procedure (local stack)

1. `docker compose ps` and `docker compose logs nakama --tail 200` (or `postgres`); read `LivingFrontier.log` for the matching timestamp.
2. If the module failed to load after an edit, `node --check Backend/nakama/index.js`, fix, `docker compose restart nakama`, wait for healthy.
3. If a save is rejected: search for `Save rejected for` / `economy_conflict` / `stale_sequence` in the server log.
   `economy_conflict` is expected when a trade/transfer changed the stored balance while a save was in flight; the
   server reloads the stored document and re-saves automatically. Persistent rejection is a defect to record in KNOWN_ISSUES.md.
4. If data is corrupt: stop Nakama, restore the last dump, restart, verify with `lf_load_character` / `lf_load_world`.
5. Rotate any exposed credential and record the incident in CURRENT_STATUS.md and KNOWN_ISSUES.md.
6. To remove an abusive line from the chat archive, call the backend RPC `lf_chat_delete` with `{ \"seq\": <n> }` as the world-server account (it removes that one archived line, keeps the seq counter monotonic, and logs `lf_chat_delete removed seq N` in the Nakama log). This is archive-only: connected clients keep their in-memory transcript until the relay rotates or the server restarts, and `ops_report.mjs` can confirm the archive afterwards. See `AUDITS/2026-12-28-chat-moderation-delete.md`.

## Security and credentials

- Never commit `.env`, real credentials or production keys. Dev placeholders in `.env.example` must be changed before any shared environment. See SECURITY.md.
- The world-session RPCs (`lf_save_world` / `lf_load_world`) are restricted to the game server's own account; the chat archive and trade RPCs validate the caller.

## Not implemented (production readiness gaps)

No CI deployment job, no container images for game servers, no regional routing, no server health-monitoring service,
no automated database failover, no paid infrastructure. Production deployment stays disabled until funded and authorised.
