# ADR-0001 — Production stack (free-first)
Status: Accepted (Phase 0)

## Context
Solo/indie-scale studio, Windows laptop (24 GB RAM, RTX 5050 8 GB), zero-budget constraint,
photorealistic persistent-world ambition. Expensive proprietary APIs/services excluded.

## Decision
Unreal Engine 5 (C++ + Blueprints) · Blender/Krita/Material Maker/Audacity · Nakama (open-source
game backend) · PostgreSQL · Redis (optional cache) · Docker · Git+LFS · GitHub Actions ·
OpenTelemetry/Prometheus/Grafana (observability, later phases).

## Consequences
Best free path to photoreal UE rendering; Nakama avoids re-implementing auth/social/matchmaking.
Constraint: laptop is below Epic's recommended dev spec → reduced editor scalability, small maps,
cloud GPU only for batch/experiments. Paid services need explicit owner approval (ever).
