# PRODUCTION ROADMAP — THE LIVING FRONTIER

Each phase ships a functioning, testable deliverable. No phase-skipping; no mass content before systems are stable.

| Phase | Deliverable | Exit evidence |
|---|---|---|
| 0 Studio foundation | Repo, docs, agents/skills/rules, toolchain, backend skeleton | `docker compose` healthy; this roadmap + CURRENT_STATUS tracked |
| 1 Vertical slice | One polished region: character, exploration, 1 creature+1 threat, 1 system (gather→craft→use), weather, audio | Playable end-to-end, perf measured on reference hw |
| 2 Multiplayer foundation | Nakama auth, persistence, dedicated server, 2–10 players, authoritative movement, reconnect | Multi-client test pass |
| 3 Persistent world | World coordinator, zones, persistent settlements/resources/world state, handoff | Crash-restore test pass |
| 4 Core loop | Crafting, inventory, progression, NPC AI, missions, social, economy, world events | Loop playtest + exploit tests |
| 5 MMO scale testing | Load/orchestration/interest-mgmt/DB scaling/anti-cheat/recovery | Evidence-based capacity report (no claims without data) |
| 6 Content production | More environments/creatures/settlements/narrative/VFX/animation/music/cinematics | Content-complete RC |
| 7 Cross-platform | Controller/input abstraction, platform identity, cross-play, scalability profiles, console/mobile validation | Validated additional builds |
| 8 Launch & live ops | Production deploy, backups, monitoring, support, updates, security response, balancing | Operational live game |

Current phase: **0** (see CURRENT_STATUS.md for blockers: Unreal/VS/Blender installs pending).
