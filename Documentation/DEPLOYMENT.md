# DEPLOYMENT — THE LIVING FRONTIER

Environments: local (Docker compose) → dev (small cloud) → staging → production (regional).
Every release needs: clean-package proof, install test, rollback plan, backup/restore proof.

## Current (Phase 0)
Local only: `docker compose up -d postgres nakama` (see README). Dev placeholder credentials in
`.env.example` MUST be changed before any shared environment. No production deployment exists.

## Later (by phase)
GitHub Actions CI (compile/tests/asset checks) → packaged Windows build → dedicated-server images →
regional fleet + PostgreSQL backups + monitoring/alerts → staged rollout with rollback.
Free notebook/GPU tiers (Kaggle/Colab/Modal/Oracle Free) are for experiments/batch only —
not persistent low-latency game-server infrastructure. A real global MMO needs funded infra eventually.

Release rule: no push to `main` without green CI + review; no prod deploy without owner approval.
