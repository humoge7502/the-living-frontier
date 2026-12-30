# Backup / restore drill — 2026-12-30

Closes the open release-checklist item "Backup/restore drill performed and recorded" at the
same-host level. The earlier record said a full PostgreSQL dump/restore drill had **not** been
performed (OPERATIONS.md); this is that drill, with real output.

## Setup

- Dev stack `livingfrontier`: `postgres:16-alpine` + `heroiclabs/nakama:3.24.0`, DB `nakama`
  (13 MB at drill time). No game processes were running (checked `tasklist` before the dump), so
  the database was quiescent.
- Dump file: `.git/backup_drill_2026-12-30.sql` (git-ignored scratch, 1,826,711 bytes, 17 tables,
  17 `COPY` blocks). Raw count files: `.git/backup_drill_src.txt`, `.git/backup_drill_dst.txt`.

## 1. Backup

```
docker compose exec -T postgres pg_dump -U livingfrontier -d nakama --no-owner --no-privileges \
  > .git/backup_drill_2026-12-30.sql
```

Exit 0, stderr empty. Duration ~1 s.

## 2. Restore into a fresh database

```
docker compose exec -T postgres psql -U livingfrontier -d postgres -c "CREATE DATABASE lf_restore_drill"
docker compose exec -T postgres psql -U livingfrontier -d lf_restore_drill -v ON_ERROR_STOP=1 -q \
  < .git/backup_drill_2026-12-30.sql
```

Exit 0, **0 stderr lines** (no errors, no warnings).

## 3. Verification A — row counts and document hashes (source vs restored)

Same SQL against both databases (`diff` of the two outputs: **identical**):

| Check | Source `nakama` | Restored `lf_restore_drill` |
|---|---|---|
| storage rows (all collections) | 1754 | 1754 |
| lf_character | 912 | 912 |
| lf_market (new) | 17 | 17 |
| lf_trade | 807 | 807 |
| lf_transfer | 16 | 16 |
| lf_world docs | 1 | 1 |
| lf_chat docs | 1 | 1 |
| users | 1063 | 1063 |
| lf_audit_log rows | 3582 | 3582 |
| world document seq | 2317 | 2317 |
| world document md5 | 54cb142e640fd80c9afd800dd67a2847 | same |
| chat archive md5 | 436db1b7124a6a6642402a470d2808dc | same |

## 4. Verification B — functional read through Nakama on the restored DB

A throwaway Nakama container (`lf_restore_nakama`, same image + same read-only module mount, on
the compose network, host port 127.0.0.1:17350) was pointed at `lf_restore_drill` by substituting
the database name inside the compose-provided connection string (no `.env` read). It came up
healthy (`/healthcheck` 200) and answered over the realtime WebSocket
(`.git/restore_drill_check.mjs`):

- `lf_load_world` as the world account -> `ok=true, seq=2317, structures=8, settlements=9,
  worldEvent={"kind":"none","nextIn":148,"remaining":0,"nextIsSalvage":true}` — the world document,
  its structures, settlements and persisted event schedule all survived the dump/restore.
- `lf_health` -> `ok=true`.
- `lf_market_browse` as a fresh account -> `ok=true, total_open=1` — the one open Frontier Exchange
  listing (1 FerriteShard, price 5, the leftover from the first auth-probe run) with its escrow
  intact.

Cleanup: container removed (`docker rm -f lf_restore_nakama`), restore database dropped
(`DROP DATABASE lf_restore_drill`). The dev `nakama` database was never modified by the drill.

## 5. Defect found and fixed during the drill

The restored container's `lf_health` reported `"version":6` even though the market module (v7)
was loaded — the `health` RPC's version field had not been bumped when the Frontier Exchange
landed (only the log line said v7). Fixed in `Backend/nakama/index.js`: `lf_health` now returns
`version: 7` plus `market: "lf_market"` and `marketRpc: true`; dev Nakama restarted, `lf_health`
verified (`version:7`, `market:"lf_market"`, `marketRpc:true`).

## Limits (honest)

- **Same host, same PostgreSQL container, same disk.** This proves the dump is complete,
  restorable and readable through Nakama; it is **not** a clean-machine / off-host disaster
  recovery test. An off-host backup copy and a restore on a clean machine remain open for a real
  deployment.
- Nakama was not stopped during `pg_dump` (pg_dump's MVCC snapshot is consistent); no game
  processes were running, so the database was quiescent anyway. Restoring *over* the live
  database (the OPERATIONS.md incident step) was not exercised — the drill restored into a
  separate database instead, deliberately avoiding any live overwrite.
- Restore time for a 1.8 MB dump is ~1 s; no large-database timing.
