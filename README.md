# THE LIVING FRONTIER (working title — verify trademark before any release)

Original persistent-world sci-fi exploration / survival / civilization-building game.
**"A world that remembers."** Player actions change regions, ecosystems and settlements persistently.

> Status: **playable persistent multiplayer vertical slice (stylized early-prototype visuals).**
> A listen-server session with server-authoritative inventory, crafting, building, trading, chat
> (`/tell`, `/reply`), Frontier Exchange market RPCs, Frontier Guilds RPCs, missions, world events
> and persistence runs with 2, 5, 10 and 15 real clients (**27/27 harness gates, authority 19/0**,
> exe 13:59:24, 2026-12-30); accounts sign in through Nakama and characters, discoveries, missions
> and the world document persist. Art is original but still early: Blender-authored meshes, a sky
> atmosphere + terrain heightfield + generated regolith textures, synthesized audio; no animation
> (see KNOWN_ISSUES KI-011). There is **no dedicated-server target** in the installed engine
> (KI-007) and the packaged build has not been tested on a clean machine - not production-ready.
> See `CURRENT_STATUS.md`, `Documentation/KNOWN_ISSUES.md` and `Documentation/RELEASE_CHECKLIST.md`
> for exactly what is and is not done. Build/run/test/package commands: [BUILD_AND_RUN.md](BUILD_AND_RUN.md).
> Registers: `Documentation/IP_REGISTER.md` (IP/provenance), `RISK_REGISTER.md`, `COMMERCIAL_READINESS.md`, `ACQUISITION_DATA_ROOM_INDEX.md`, `ASSET_LICENCES.md`.
> Honest scope: PC vertical slice first -> small multiplayer -> persistent world -> scale by measurement.
> We do **not** attempt a simultaneous global photoreal MMO. Architecture is designed to scale into one.

## Stack (free-first)

| Layer | Choice |
|---|---|
| Engine | Unreal Engine 5 (C++ + Blueprints), Windows PC first |
| 3D | Blender (+ Krita, Material Maker, Audacity) |
| Multiplayer services | Nakama (auth, friends, parties, matchmaking, chat) |
| World simulation | Separate UE dedicated-server layer — Nakama matches are **not** the MMO sim |
| Data | PostgreSQL (durable), Redis (cache/ephemeral, optional) |
| Infra | Docker, Git + Git LFS, GitHub Actions, OpenTelemetry/Prometheus/Grafana (later) |

## Dev machine (audited 2026-12-24)

Core i7-240H (10c/16t) · 24 GB RAM · RTX 5050 Laptop **8 GB VRAM** · ~785 GB free disk.
Implication: UE editor at **reduced scalability**, small dev maps, incremental builds.
Full-quality photoreal iteration needs better workstation/cloud GPU later — planned, not assumed.

Present: Git+LFS, Docker, Claude Code, Node 26, Python 3.12, **Unreal Engine 5.7.4, Visual Studio 2022
(C++ game dev), Blender 5.3.1**. The only toolchain gap left is Epic's optional dedicated-server support
for the installed build (see KI-007) — not an install the owner can fix from this repo.

## Repo layout

```
Game/            UE project (created once UE installed) — modules: LFCore, LFGameplay,
                 LFCharacters, LFWorld, LFNetworking, LFEconomy, LFAI, LFUI
Backend/         nakama/ · world-coordinator/ · persistence/ · gateway/ · migrations/
Infrastructure/  docker/ · monitoring/ · deployment/ · environments/
Tools/           asset-validator/ · world-generator/ · build-tools/ · performance-tools/
Tests/           Unit/ Integration/ Multiplayer/ Performance/ Security/
Documentation/   design docs + DECISIONS/ (ADRs)
.claude/         agents/ (28) · skills/ (18) · rules/ (8) · commands/
docker-compose.yml  local Nakama + PostgreSQL (+ Redis profile)
CURRENT_STATUS.md   living status: works / incomplete / failed / tested / next 5
```

## Quick start (backend only — no engine needed)

```powershell
Copy-Item .env.example .env        # then change the passwords
docker compose up -d postgres nakama
docker compose ps                  # expect healthy
# Nakama console: http://127.0.0.1:7351  (credentials in .env)
```

## Backend tests

With the local stack running, one command runs the backend suites that are safe on a shared dev
world (throwaway accounts only):

```powershell
node Tests/run_backend_suites.mjs
```

`--world` also runs the world-persistence suite; it expects a fresh world document, so use it only
on a disposable stack (CI runs it against an ephemeral compose stack via the `backend-integration`
job in `.github/workflows/ci.yml`):

```powershell
node Tests/run_backend_suites.mjs --world
```

## Build and run the game

Engine build, running the game and the multiplayer harness, backend suites, packaging and CI are
documented in [BUILD_AND_RUN.md](BUILD_AND_RUN.md). The short version for a local build:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1
```

## Install checklist (tool status is tracked in CURRENT_STATUS.md; originally 0/13) → tracked in CURRENT_STATUS.md)

```powershell
winget install --id BlenderFoundation.Blender -e
winget install --id Microsoft.VisualStudio.2022.Community -e   # select: Desktop dev w/ C++, Game dev w/ C++
# Unreal Engine 5: Epic Games Launcher -> Library -> Install (needs Epic account; GUI step)
```

Claude plugins/MCP (run inside Claude Code at repo root):
`/plugin install unreal-engine-skills-for-claude-code@claude-plugins-official`,
`npx ctx7 setup --claude`, `claude mcp add playwright npx @playwright/mcp@latest`.
Unreal MCP: enable `Unreal MCP` + `All Toolsets` in UE, restart, console
`ModelContextProtocol.GenerateClientConfig ClaudeCode`. **Localhost only — never expose :8000.**

## Rules that matter

No direct commits to `main` · secrets never in git · every feature has tests + acceptance criteria ·
server-authoritative for inventory/currency/progression/world changes · no unlicensed assets ·
never claim done without compile+test evidence. Details: `.claude/rules/`, `Documentation/`.
