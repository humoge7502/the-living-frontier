# Backend/nakama

Nakama server modules (TypeScript/Lua/Go runtime modules) will live here and are mounted
read-only into the container at `/nakama/data/modules` (see `docker-compose.yml`).

Scope reminder (ADR-0002): Nakama = identity, friends, parties/guilds, matchmaking, chat.
It is **not** the persistent world simulator — that layer is `Backend/world-coordinator/`
plus UE dedicated servers. No modules exist yet (Phase 0); add the first one only with
Phase 2 authentication work, with tests.
