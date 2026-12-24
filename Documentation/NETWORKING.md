# NETWORKING — THE LIVING FRONTIER

## Authority model (non-negotiable)
Server-authoritative. Client predicts movement/presentation only. Inventory, currency, crafting,
progression, settlement and world-state changes are validated server-side, transactional and
idempotent. **Never trust the client with valuable state.**

## Build order (each step load-tested before the next)
1. Identity — secure registration/session (Nakama auth).
2. Character — server-validated character data, persistence.
3. Movement — prediction + server reconciliation.
4. Replication — relevance/interest-based updates only (nearby/relevant entities).
5. Zones — server-controlled regional simulation (UE dedicated servers).
6. Persistence — crash-safe character/world saves (PostgreSQL).
7. Inventory/crafting/economy — validated, idempotent transactions.
8. Social — parties/guilds/chat (Nakama).
9. World events, matchmaking (region/latency-aware), anti-cheat telemetry, recovery/reconnect.

## Components to engineer (Nakama does NOT provide these)
World coordinator (zone ownership/routing) · zone servers · interest management ·
persistence service · regional handoff · crash recovery/restore · anti-cheat validation.

## Quality targets (measure; don't claim)
Stable tick = **20–30 Hz** initial target (workload-dependent) · bounded replication bandwidth ·
reconnect without duplicated rewards · zero lost committed world changes · graceful recovery ·
bot load-tests with realistic movement/combat/AI/persistence *together* before real players.
"100 bots connect" is not production evidence.

## Failure behaviour
Duplicate/replayed economic requests must be no-ops. Zone crash → restore from last committed
PostgreSQL state; uncommitted changes are discarded loudly (logged), never silently half-applied.
