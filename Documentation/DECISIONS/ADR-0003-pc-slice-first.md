# ADR-0003 — Polished PC vertical slice before MMO scale / cross-platform
Status: Accepted (Phase 0)

## Context
Attempting a massive MMO + all platforms + photoreal open world simultaneously is a multi-year,
funded-infrastructure programme. The binding constraint is proving *fun* and *feel*.

## Decision
Phase 1 = one exceptionally detailed region, one character, one creature pair, one complete
interactive system, weather + spatial audio (GAME_DESIGN.md exit criteria). Multiplayer (Phase 2),
persistence (3), scale (5) and platforms (7) follow in order.

## Consequences
Architecture stays MMO-capable (server authority, modules, Nakama separation) without paying
MMO-scale costs before the core loop earns it. First-10-minutes quality gates all expansion.
