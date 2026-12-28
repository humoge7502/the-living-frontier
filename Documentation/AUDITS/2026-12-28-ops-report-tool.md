# 2026-12-28 - Read-only operations audit report tool (T-082)

## Why

The backend now stores character documents, trades, credit transfers, a world document, the chat
archive and an `lf_audit_log` table, but an operator/moderator had to write SQL by hand to review
activity. Phase 7 asks for administrative tools for reviewing abnormal economic activity and
Phase 9 for moderation/administrative controls; KI-028 notes the chat archive had no review
surface. This adds a READ-ONLY report that consolidates those views.

## What was added

`Tools/build-tools/ops_report.mjs` - a Node script printing a Markdown snapshot from the local
PostgreSQL (Nakama storage) via `docker compose exec -T postgres psql` (dev defaults
livingfrontier/nakama, overridable via `LF_OPS_PG_SERVICE`, `LF_OPS_PG_USER`, `LF_OPS_PG_DB`):

- **Overview** - row counts for `lf_character`, `lf_trade`, `lf_transfer`, `lf_world/world_main`,
  `lf_chat/chat_main`, `lf_audit_log`.
- **Highest credit balances** (top N, default 15) - character id, name, level, credits, seq,
  completed-mission count.
- **Trades by status** - counts plus sums of giveCredits / requestCredits.
- **Largest accepted trades** - trade id, from/to character, give/request credits.
- **Largest same-account credit transfers** - key, from/to, amount, at.
- **Audit log** - top actions with counts and the most recent N rows (time, action, character, seq).
- **Chat archive** - archive seq / stored message count (newest 200 kept) and the newest N messages
  (seq, speaker, text, at).
- **Heuristic review flags** - simple thresholds over stored values (characters with credits
  >= 1,000,000; accepted trades >= 50,000; pending trades >= 100,000; transfers >= 100,000).
  Thresholds are overridable via `LF_OPS_HIGH_CREDITS`, `LF_OPS_HIGH_TRADE`,
  `LF_OPS_HIGH_PENDING`, `LF_OPS_HIGH_TRANSFER`. The report says explicitly that flags are review
  hints, not proof of abuse.

Usage: `node Tools/build-tools/ops_report.mjs [--limit N] [--out file.md]`.

Only SELECT statements are issued (read-only).

## Verification (executed)

- `node Tools/build-tools/ops_report.mjs --limit 4` on the dev stack printed a complete report:
  overview (354 characters, 363 trades, 9 transfers, 1 world document, 1 chat archive, 1,558 audit
  rows at the time), top balances (top: char_Krishna-81EB8CE19089, level 54, credits 1,152, 3
  missions), trade statuses (cancelled 185 / accepted 175 / pending 3), largest accepted trades,
  transfers, audit action counts (save 774, trade_escrow:1 305, trade_refund:1 147, ...), recent
  audit rows, chat archive (seq 22, 22 stored messages, newest speaker/text list) and the flags
  table (all zero at the default thresholds).
- `--limit 3 --out .git/ops_report_test.md` wrote the Markdown file (verified the chat and flags
  sections from the written file).
- Failure mode: with `LF_OPS_PG_SERVICE=nonexistent_service` the script exits 1 with
  `ops_report failed: psql failed (exit 1): service "nonexistent_service" is not running`.
- Not wired into CI (needs the Postgres container / Docker); it is an operator tool.

## Limits

- Read-only review aid; there are no actions (ban, mute, delete/redact chat message, freeze
  credits) - those moderation controls are still not implemented.
- The thresholds are heuristics over stored values; they do not detect sophisticated abuse and are
  not anti-cheat.
- The report shows `Closed at (epoch)` for accepted trades, but accepted records in this store do
  not carry `closedAt` (the column is empty; the raw record has no such field).
- It talks to the local Docker compose Postgres with the dev defaults; production would need
  credentials/connection parameters (not configured in the repo).
- It reads the *current* storage values as stored by Nakama (not a ledger replay); `lf_audit_log`
  has 12 action groups shown at most.
