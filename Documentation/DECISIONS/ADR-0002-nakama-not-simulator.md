# ADR-0002 — Nakama is the control plane, not the world simulator
Status: Accepted (Phase 0)

## Context
Nakama provides authoritative fixed-tick match logic, but matches are isolated instances.
A persistent planetary MMO needs zone ownership, interest management, handoff and recovery —
a seamless persistent simulation is not automatically a Nakama match.

## Decision
Use Nakama for accounts, friends, parties/guilds, matchmaking, chat and session services.
Engineer the world-simulation layer separately: world coordinator + UE dedicated-server zone
fleet + persistence service + interest management + handoff + crash recovery.

## Consequences
More upfront design honesty, less magical thinking. Start as modular monolith; split services
only on measured scaling evidence. Never market-play "Nakama therefore MMO-ready".
