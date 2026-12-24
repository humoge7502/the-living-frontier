-- THE LIVING FRONTIER — initial database bootstrap (runs once on fresh volume via initdb.d)
-- Nakama owns the `nakama` database schema (managed by `nakama migrate up`).
-- Game persistence lives in its own database so migrations/ownership stay separate.
CREATE DATABASE livingfrontier;
\c livingfrontier
CREATE EXTENSION IF NOT EXISTS pgcrypto;

-- Marker table: real game tables (accounts profile, characters, inventory ledger,
-- settlements, world-state) arrive in Phase 2/3 with reviewed migrations.
CREATE TABLE IF NOT EXISTS lf_schema_meta (
    version     TEXT PRIMARY KEY,
    applied_at  TIMESTAMPTZ NOT NULL DEFAULT now()
);
INSERT INTO lf_schema_meta (version) VALUES ('001_init') ON CONFLICT DO NOTHING;
