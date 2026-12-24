# THE LIVING FRONTIER — project instructions

Read first: `CURRENT_STATUS.md`, `Documentation/GAME_DESIGN.md`, `Documentation/TECHNICAL_DESIGN.md`, `Documentation/PRODUCTION_ROADMAP.md`.

## Non-negotiables
- Server-authoritative for inventory/currency/progression/world changes (Documentation/SECURITY.md, NETWORKING.md).
- No secrets in git; no unlicensed assets (Documentation/ASSET_LICENCES.md); no direct commits to `main`.
- Nothing is "done" without compile + relevant tests + evidence. Never disable tests to go green.
- Modular monolith first; Nakama is control plane, not the world simulator (ADR-0002).
- Paid services / prod deploys / destructive ops need explicit owner approval.

## Team
28 specialists in `.claude/agents/` coordinated by game-director / technical-director / production-manager.
Max 4-6 active at once; never parallel-edit the same files. Skills in `.claude/skills/`, rules in `.claude/rules/`.

## Phase discipline
Follow PRODUCTION_ROADMAP.md in order. Phase 1 = polished PC vertical slice before MMO scale (ADR-0003).
