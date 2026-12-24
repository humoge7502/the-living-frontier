# TECHNICAL DESIGN — THE LIVING FRONTIER

## Principles
Modular monolith first; extract services only on measured need. Server-authoritative for all
valuable state. Small polished world before large world. No Kubernetes/event-streaming/microservice
fan-out before a working multiplayer prototype exists.

## Modules (Unreal, `Game/Source/`)
| Module | Owns |
|---|---|
| LFCore | Types, logging, config, save abstractions, shared utilities |
| LFGameplay | Movement, interaction, exploration, survival verbs |
| LFCharacters | Player/NPC characters, animation hooks, equipment |
| LFWorld | Terrain streaming, ecology/weather/resource simulation hooks, settlements |
| LFNetworking | Replication config, RPCs, interest management, Nakama client bridge |
| LFEconomy | Inventory, crafting, trading (server-validated) |
| LFAI | Creatures/NPC behaviour trees/state machines |
| LFUI | HUD/menus (UMG), accessibility, input abstraction |

Dependencies flow downward only (LFGameplay → LFCore). Cross-module APIs via headers in the owning module.

## Backend topology (target)
Client (UE) → Gateway (auth/session/region routing/rate limits) → Nakama (accounts, friends,
parties/guilds, matchmaking, chat) → World Coordinator (zone ownership, player routing, handoff)
→ UE Dedicated Server fleet (authoritative sim/physics/combat/AI) → Persistence (PostgreSQL;
Redis cache optional) → Object storage (assets/backups) → Observability (OTel/Prometheus/Grafana).

**Key decision:** Nakama match logic is isolated per-match — it is the control plane, NOT a seamless
persistent-planet simulator. The world-sim layer is engineered separately (interest management,
zone handoff, crash recovery). See DECISIONS/ADR-0002.

## Rendering (UE5, profile-gated — never all-on-everywhere)
Nanite · Lumen GI/reflections · Virtual Shadow Maps · MegaLights (where suitable) · Niagara ·
PCG · World Partition · Chaos · TSR · MetaHuman (realistic humans) · Motion Matching ·
Sequencer · MetaSounds. Separate scalability profiles for editor-dev / PC-high / PC-low / console / mobile.
Dev-machine profile: reduced scalability, small maps (24 GB RAM, RTX 5050 8 GB VRAM).

## Data ownership
PostgreSQL = durable truth (accounts, characters, inventory transactions, settlements, world history).
Redis = ephemeral/cache/queues only, never sole copy of valuable state. All economy mutations are
idempotent, transactional, server-side. See SECURITY.md.

## Build/version control
Git + LFS (`.gitattributes` tracks .uasset/.umap/.blend/etc.). Branches: main (protected),
develop, feature/*, fix/*, content/*, release/*, hotfix/*. CI: compile, tests, asset checks (Phase 2+).
