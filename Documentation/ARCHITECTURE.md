# ARCHITECTURE — THE LIVING FRONTIER

**This file is an index + short map.** Canonical design: [`TECHNICAL_DESIGN.md`](TECHNICAL_DESIGN.md),
ADRs in [`DECISIONS/`](DECISIONS/), networking contract in [`NETWORKING.md`](NETWORKING.md),
economy in [`ECONOMY_DESIGN.md`](ECONOMY_DESIGN.md), world in [`WORLD_LORE.md`](WORLD_LORE.md) /
[`GAME_DESIGN.md`](GAME_DESIGN.md).

## Topology

```
 Unreal client processes (Win64 Game target, monolithic)
        │  replicated actors + Server/Client RPCs over IpNetDriver (listen host)
        ▼
 Host process: LivingFrontier.exe "LandingBasin?Listen" -port=7777   (authoritative gameplay)
        │  ULFNakamaClient (HTTP auth + realtime WebSocket RPCs, per-player sessions)
        ▼
 Nakama 3.24.0 (JS runtime module Backend/nakama/index.js, control plane — ADR-0002)
        │  nk.storageRead/Write (compare-and-swap), lf_audit_log via SQL
        ▼
 PostgreSQL 16 (Docker: livingfrontier-postgres-1)
```

## Unreal project (`Game/LivingFrontier.uproject`, UE 5.7.4)

| Module | Source files | Role |
|---|---|---|
| `LFCore` | 2 | shared core types (skeleton) |
| `LFGameplay` | 72 | player character, controller, HUD + all UMG widgets, resources, workbench, vendor, structures, settlement registry, mission component, trade session, chat relay/widget, discovery sites, world event director, visual capture, auto-test reporter |
| `LFCharacters` | 2 | character module (skeleton) |
| `LFWorld` | 6 | `ALFBlockoutGenerator` (seeded basin layout), `ALFDayCycle` |
| `LFNetworking` | 6 | `ULFNakamaClient` / types / test |
| `LFEconomy` | 2 | economy module (skeleton; economy logic lives in LFGameplay + backend) |
| `LFAI` | 8 | `ALFCreature` base + `ALFGrazer` / `ALFPredator` |
| `LFUI` | 2 | UI module (skeleton; widgets live in LFGameplay) |

Targets: `LivingFrontier` (Game, the client + listen host), `LivingFrontierEditor`,
`LivingFrontierServer` (`TargetType.Server`, builds only on an engine distribution that supports
Server targets — see KI-007).

## Authoritative data

- **Character**: Nakama storage collection `lf_character`, key `<characterId>`, fields
  `seq`, `idempotencyKey`, `economyRevision`, `name`, `level`, `xp`, `credits`, `hasScanner`,
  `position`, `inventory[{id,count}]`, `discoveries[]`, `missions[]`. Saves are validated, bounded,
  replay-safe (idempotency key) and rollback-safe (monotonic seq, economyRevision guard).
- **World**: `lf_world` key `world_main` under the system user, writable only by the world-server
  account (`lf_save_world` / `lf_load_world`); contains structures, settlements and the world-event
  schedule. Debounced saves, flush on shutdown, restore on boot.
- **Trade / market / guilds / chat**: `lf_trade` (two-party escrow), `lf_market` (Frontier Exchange
  listings, `permissionRead` public), `lf_guild` (shared guild records, public read) +
  `lf_guild_member` (per-account membership pointer), `lf_ratelimit` (economy RPC fixed-window
  counters, one per account), `lf_chat` key `chat_main` (bounded archive, 200 messages).
- **Audit**: `lf_audit_log` SQL table (best effort, never fails a committed write).
- **Auth**: email accounts via Nakama; `ULFLocalPlayer` provides a persisted dev identity for
  guest play; account flows use `lf_list_characters` / `lf_create_character`.

## Server-authority rules (enforced in code)

1. Clients request; the server decides (`ServerInteract`, `ServerScan`, `ServerBuild`,
   `ServerBuildBeacon`, `ServerDemolish`, `ServerSetSprinting`, `ServerRequestTrade/Accept/Cancel`,
   `ServerCraftScanner`, `ServerCraftMedkit`, `ServerUseMedkit`, `ServerSay`, `ServerWhisper`).
2. Every Server RPC re-validates on the server: range re-trace, cost/affordability, ownership,
   inventory state, rate limits. Client-side inventory writes are refused (`AddResource` no-ops
   without authority; verified by the harness gate "Client inventory writes refused").
3. Backend mutations are transactional, idempotent, compare-and-swap, bounded, and audited
   (`Backend/nakama/index.js`, `Documentation/SECURITY.md`).

## Presentation

- All UI is C++ UMG widgets in `LFGameplay` (main menu, HUD, 10 panels, settings).
- Art pipeline: `Art/Source/generate_assets.py` (Blender, original meshes) →
  `Art/Source/import_assets.py` (Unreal import, collision rebuilt as simple boxes) →
  `Tools/world-generator/make_landing_basin.py` (materials + map) → cook.
- Audio pipeline: `Art/Source/generate_audio.py` (stdlib synth WAVs) → `Art/Source/import_audio.py`.
- Screenshots: `-lfvisualqa` (`ALFVisualCapture`) captures 5 fixed vantage points.
