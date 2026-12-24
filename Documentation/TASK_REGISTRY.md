# TASK REGISTRY — THE LIVING FRONTIER

Maintained by production-manager. Status: todo | doing | blocked | done (done = verified evidence linked).

| ID | Task | Owner | Pri | Deps | Status | Acceptance / evidence |
|---|---|---|---|---|---|---|
| T-001 | Audit dev machine + toolchain | technical-director | P0 | — | done | 2026-12-24 audit in CURRENT_STATUS.md |
| T-002 | Repo skeleton, docs, ADRs, LFS rules | technical-director | P0 | T-001 | done | This commit (Phase 0) |
| T-003 | 28 agents / 18 skills / 8 rules / 7 commands | tools-engineer | P0 | T-002 | done | Generator run counts 28/18/8/7 |
| T-004 | Local backend: Postgres+Nakama compose | backend-engineer | P0 | T-002 | done* | `docker compose up` healthy (*evidence in CURRENT_STATUS) |
| T-005 | Install Unreal Engine 5 (Epic Launcher) | owner | P0 | — | blocked | GUI + Epic account; then `UnrealEditor` launches |
| T-006 | Install Visual Studio 2022 C++ game-dev workload | owner | P0 | — | blocked | `cl.exe` + "Game development with C++" workload present |
| T-007 | Install Blender | owner | P1 | — | blocked | `blender --version` works (one winget command) |
| T-008 | Install Claude plugins: Unreal skills, Context7, Playwright MCP | owner+tools-engineer | P0 | T-005 | todo | `/mcp` shows unreal-mcp; Context7 responds |
| T-009 | Enable Unreal MCP + All Toolsets; generate Claude config (localhost only) | unreal-architect | P0 | T-005,T-008 | todo | `ModelContextProtocol.GenerateClientConfig ClaudeCode` done; :8000 never exposed |
| T-010 | Create UE project `LivingFrontier` with module skeletons | unreal-architect | P1 | T-005,T-006 | todo | Project compiles (Development Editor, Win64) |
| T-011 | Phase 1 dev map: landing basin blockout + reduced-scalability profile | world-builder + graphics-engineer | P1 | T-010 | todo | Playable blockout; perf baseline recorded |
| T-012 | Phase 1 slice: controller, exploration, grazer+predator, gather->craft->use, weather/audio | gameplay-engineer + npc-ai-engineer | P1 | T-011 | todo | GAME_DESIGN Phase-1 exit criteria verified |
| T-013 | Phase 2: Nakama auth + dedicated server, 2-10 players, authoritative movement | multiplayer-engineer + backend-engineer | P2 | T-012 | todo | Multi-client test evidence (NETWORKING.md) |
