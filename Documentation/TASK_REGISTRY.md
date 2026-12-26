# TASK REGISTRY — THE LIVING FRONTIER

Maintained by production-manager. Status: todo | doing | blocked | done (done = verified evidence linked).

| ID | Task | Owner | Pri | Deps | Status | Acceptance / evidence |
|---|---|---|---|---|---|---|
| T-001 | Audit dev machine + toolchain | technical-director | P0 | — | done | 2026-12-24 audit in CURRENT_STATUS.md |
| T-002 | Repo skeleton, docs, ADRs, LFS rules | technical-director | P0 | T-001 | done | This commit (Phase 0) |
| T-003 | 28 agents / 18 skills / 8 rules / 7 commands | tools-engineer | P0 | T-002 | done | Generator run counts 28/18/8/7 |
| T-004 | Local backend: Postgres+Nakama compose | backend-engineer | P0 | T-002 | done* | `docker compose up` healthy (*evidence in CURRENT_STATUS) |
| T-005 | Install Unreal Engine 5 (Epic Launcher) | owner | P0 | — | done | UE 5.7.4 at C:\Users\shubh\Epic Games\UE_5.7; UBT build exit 0 |
| T-006 | Install Visual Studio 2022 C++ game-dev workload | owner | P0 | — | done | cl 19.44 x64 + SDK 26100; vswhere registers VC tools |
| T-007 | Install Blender | owner | P1 | — | done | Blender 5.3.1 --version verified |
| T-008 | Install Claude plugins: Unreal skills, Context7, Playwright MCP | owner+tools-engineer | P0 | T-005 | done | Plugin installed; Context7 connected; Playwright registered (warm-up pending); unreal-mcp needs engine plugin (absent in 5.7.4) |
| T-009 | Enable Unreal MCP + All Toolsets; generate Claude config (localhost only) | unreal-architect | P0 | T-005,T-008 | blocked | Engine plugins absent in 5.7.4 binary install (verified search); revisit on engine/plugin that ships them |
| T-010 | Create UE project `LivingFrontier` with module skeletons | unreal-architect | P1 | T-005,T-006 | done | UBT LivingFrontierEditor Win64 Development exit 0; headless editor smoke exit 0 |
| T-011 | Phase 1 dev map: landing basin blockout + reduced-scalability profile | world-builder + graphics-engineer | P1 | T-010 | todo | Playable blockout; perf baseline recorded |
| T-012 | Phase 1 slice: controller, exploration, grazer+predator, gather->craft->use, weather/audio | gameplay-engineer + npc-ai-engineer | P1 | T-011 | todo | GAME_DESIGN Phase-1 exit criteria verified |
| T-013 | Phase 2: Nakama auth + dedicated server, 2-10 players, authoritative movement | multiplayer-engineer + backend-engineer | P2 | T-012 | doing | **Listen-server multi-client evidence PASS 2026-12-25** (server + 2 clients, plus reconnect): `Documentation/AUDITS/2026-12-25-phase2-authority-evidence.md`. Replicated inventory/scanner/node-charges; `ServerInteract` RPC with server-side re-trace; out-of-range harvest rejected, in-range accepted; client-side inventory write refused. Nakama REST auth PASS. **Still blocked:** true dedicated-server target — Launcher installed build has no Win64 Server platform (`UEBuildTarget.cs:1298`); listen server is the interim substitute, not an equivalent. **Not done:** Nakama↔game-session integration, persistence across server restart, latency/load testing (2 clients evidenced, not 10). |
| T-014 | Phase 1 blockout slice: character/camera/interact/gather + LandingBasin map | gameplay-engineer + world-builder | P1 | T-010 | done* | Build exit 0; headless -game 75s stable, world up for play (*owner PIE feel pass pending) |
| T-015 | Creature pair (grazer + predator) readability | npc-ai-engineer | P1 | T-014 | done* | Grazer wander/flee + predator chase/lunge in code; headless spawn logs verified (*owner PIE behaviour pass pending) |
| T-016 | Crafting completion (workbench, ferrite tool) | game-design-director | P1 | T-014 | done* | 3x Ferrite → Scanner implemented + range effect (*owner PIE loop pass pending) |
| T-017 | Weather transition + spatial ambience | graphics-engineer + audio-director | P1 | T-014 | done* | Day-cycle-lite (sun sweep/tint + fog drift) verified headless; storms/audio remain future art tasks |
| T-018 | Phase 2 replication layer: authoritative inventory, interaction RPC, replicated actors | multiplayer-engineer | P2 | T-014 | done | Character inventory (`TArray<FLFInventoryEntry>` — UHT rejects replicated TMap) + scanner flag replicate; `ServerInteract` Server-RPC re-traces server-side; node charges replicate with `OnRep`; creature AI server-gated; basin server-built only. Verified: build exit 0, cook exit 0, 2 clients received replicated counters advancing from server values only |
| T-019 | Multi-client verification harness (`-lfautotest`, `ALFAutoTestReporter`) | tools-engineer + network-qa-engineer | P2 | T-018 | done | Server self-check runs the shipped interaction gate: 2 passed / 0 failed; both clients refused a direct inventory write; reconnected client re-synced to tick 121. Inert without the switch |
| T-020 | Owner interactive PIE pass + first performance baseline | owner | P1 | T-014 | todo | Human-verified feel/possession + frame-time percentiles on the reference laptop (PERFORMANCE.md budgets). Cannot be done headlessly and cannot be self-certified |
| T-021 | Character persistence to Nakama/PostgreSQL (save, restart, reload) | backend-engineer + gameplay-engineer | P2 | T-018 | done | Live evidence 2026-12-26: save seq 1 -> `docker restart` -> `Restored ... seq 1` -> save seq 2; DB row `[{FerriteShard, count 2}]`; integration suite 14/14; UE automation 3/3. See CURRENT_STATUS.md |
| T-022 | Replace blockout art with imported meshes | graphics-engineer | P1 | T-014 | doing | FBX sources under `Art/Source` + generated uassets under `Game/Content/Art`; not yet verified in-game |
