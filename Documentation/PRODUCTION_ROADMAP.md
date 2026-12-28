# PRODUCTION ROADMAP — THE LIVING FRONTIER

Each phase ships a functioning, testable deliverable. No phase-skipping; no mass content before systems are stable.

| Phase | Deliverable | Exit evidence |
|---|---|---|
| 0 Studio foundation | Repo, docs, agents/skills/rules, toolchain, backend skeleton | ✅ `docker compose` healthy (Postgres + Nakama); UBT build exit 0; roadmap + CURRENT_STATUS tracked |
| 1 Vertical slice | One polished region: character, exploration, 1 creature+1 threat, 1 system (gather→craft→use), weather, audio | 🟡 **Blockout slice playable, not exit-complete.** Movement, gather→craft→use, creatures, day-cycle and HUD verified headless and over the network. Missing: real character/creature art, audio, weather beyond day-cycle-lite, and any frame-time baseline (KI-011, T-020) |
| 2 Multiplayer foundation | Nakama auth, persistence, dedicated server, 2–10 players, authoritative movement, reconnect | 🟡 **Authority + replication verified; scope not met.** Listen server + 2 clients: server-authoritative inventory/crafting, replicated actors, reconnect re-sync — `Documentation/AUDITS/2026-12-25-phase2-authority-evidence.md`. Not done: dedicated-server target (KI-007, blocked by the Launcher installed build), Nakama↔game-session integration, persistence across restart (KI-009), testing above 2 clients |
| 3 Persistent world | World coordinator, zones, persistent settlements/resources/world state, handoff | Crash-restore test pass |
| 4 Core loop | Crafting, inventory, progression, NPC AI, missions, social, economy, world events | Loop playtest + exploit tests |
| 5 MMO scale testing | Load/orchestration/interest-mgmt/DB scaling/anti-cheat/recovery | Evidence-based capacity report (no claims without data) |
| 6 Content production | More environments/creatures/settlements/narrative/VFX/animation/music/cinematics | Content-complete RC |
| 7 Cross-platform | Controller/input abstraction, platform identity, cross-play, scalability profiles, console/mobile validation | Validated additional builds |
| 8 Launch & live ops | Production deploy, backups, monitoring, support, updates, security response, balancing | Operational live game |

Current phase: **2** — multiplayer foundation, partially met. The authority and replication layer is
verified with a real listen server and two clients; the dedicated-server target is blocked by the
Launcher installed build (KI-007). Persistence (characters, inventory, progression, world documents), account-backed identity with pilot creation/selection, missions, trading, chat, world events, settlement registry and a 24-gate two-client harness are implemented - see `CURRENT_STATUS.md`.
Phase 1 is functionally complete but not exit-complete: the art, audio and performance gates are open.
