-- 002_character_persistence.sql
-- Audit trail for authoritative character saves (Backend/nakama/main.js).
-- Character documents themselves live in Nakama's storage table (`storage`), which the
-- storage engine writes transactionally; this table records every accepted mutation so
-- support and anti-cheat work can reconstruct history without trusting the client.
--
-- Apply:  docker exec -i livingfrontier-postgres-1 psql -U livingfrontier -d nakama -f - < Backend/migrations/002_character_persistence.sql
-- Idempotent: safe to re-run.

CREATE TABLE IF NOT EXISTS lf_audit_log (
    id           BIGSERIAL PRIMARY KEY,
    user_id      UUID        NOT NULL,
    character_id TEXT        NOT NULL,
    seq          INTEGER     NOT NULL,
    action       TEXT        NOT NULL,
    created_at   TIMESTAMPTZ NOT NULL DEFAULT NOW()
);

-- Newest-first lookup per character (support tooling) and per user (account review).
CREATE INDEX IF NOT EXISTS lf_audit_log_character_idx
    ON lf_audit_log (character_id, created_at DESC);

CREATE INDEX IF NOT EXISTS lf_audit_log_user_idx
    ON lf_audit_log (user_id, created_at DESC);
