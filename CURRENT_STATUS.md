# CURRENT STATUS — THE LIVING FRONTIER

Last updated: 2026-12-24 (Phase 0 bootstrap). This file is the single living source of truth
for studio state. Update it whenever status, blockers or metrics change. No manufactured progress.

## Machine (audited)
Core i7-240H (10c/16t) · 24 GB RAM · RTX 5050 Laptop **8 GB VRAM** · ~785 GB free disk · Windows 11.
Present: Git 2.56 + LFS, Docker 29/Compose v5, Claude Code 2.1.351, Node 26, Python 3.12.
Below Epic's recommended UE dev spec (32 GB RAM) → UE editor at reduced scalability, small maps.

## What works (verified)
- Git repo initialised (branch `feat/phase0-foundation`), Git LFS rules for UE/Blender binaries, secrets git-ignored.
- Repo skeleton: Game modules (LFCore…LFUI), Backend, Infrastructure, Tools, Tests, Documentation.
- Core docs: GAME_DESIGN, TECHNICAL_DESIGN, WORLD_LORE, NETWORKING, ART_BIBLE, SECURITY, TESTING,
  PERFORMANCE, DEPLOYMENT, PRODUCTION_ROADMAP, ASSET_LICENCES, KNOWN_ISSUES + ADRs 0001–0003.
- Claude ecosystem generated: **28 agents, 18 skills, 8 rules, 7 commands** (+ CLAUDE.md, settings.json)
  via `Tools/build-tools/generate_claude_ecosystem.py`.
- **Local backend runs**: `docker compose up -d postgres nakama` → both **healthy**, Nakama console
  http://127.0.0.1:7351 returns HTTP 200, Nakama schema migrated, game DB `livingfrontier` created
  with `lf_schema_meta` = `001_init`. (Three launch bugs found+fixed during verification: binary PATH,
  `--database.address` on migrate + DSN user, Nakama 3.24 flag/name changes — all losses documented in git history.)

## What is incomplete
- No Unreal project, no game code, no client↔Nakama auth yet (Phase 1/2 work).
- CI (GitHub Actions), hooks enforcement, monitoring: designed, not yet implemented.
- UE dedicated-server/world-coordinator/persistence services: designed (NETWORKING.md), not built.

## What failed / blockers (owner action — see install checklist)
- **Unreal Engine 5 not installed** (Epic Games Launcher GUI + Epic account). Blocks T-010+.
- **Visual Studio 2022 (C++ game-dev workload) not installed**. Blocks UE C++ builds.
- **Blender not installed** — one command: `winget install --id BlenderFoundation.Blender -e`.
- Claude plugins/MCP not yet installed in Claude Code (`/plugin install unreal-engine-skills-for-claude-code@claude-plugins-official`, `npx ctx7 setup --claude`, Playwright MCP). Unreal MCP needs UE side enabled first (localhost only).

## What has been tested
2026-12-24: hardware/toolchain audit · ecosystem generator execution (counts verified) ·
`docker compose config` valid · Postgres healthy + `001_init` row queried ·
Nakama healthy + console HTTP 200. No game/multiplayer tests exist yet — honestly none claimed.

## Performance metrics
None yet (no game build). First baseline due in Phase 1 on this laptop (frame-time percentiles,
VRAM) against PERFORMANCE.md budgets. Infrastructure cost so far: **$0** (local Docker only).

## Next five tasks
1. Owner: install Blender + Visual Studio 2022 C++ game-dev workload; install UE5 via Epic Launcher.
2. Install Claude plugins/MCP; enable Unreal MCP + All Toolsets; generate ClaudeCode client config (localhost).
3. Create `Game/LivingFrontier.uproject` (modules LFCore…LFUI); prove clean Development-Editor compile.
4. Phase 1 dev map: landing-basin blockout at reduced scalability; record first perf baseline.
5. Vertical slice: controller + exploration + gather→craft→use + grazer/predator + weather/audio (GAME_DESIGN exit criteria).

## Installation checklist (honest count: 4/13 complete)
- [ ] 1. Unreal Engine + Visual Studio — **pending owner** (T-005/T-006)
- [~] 2. Git ✓, Git LFS ✓, Docker ✓, Blender ✗ (T-007)
- [ ] 3. Epic Unreal Claude plugin — pending (T-008)
- [ ] 4. Unreal MCP + All Toolsets enabled — pending (T-009, needs UE)
- [ ] 5. Context7 connected — pending `npx ctx7 setup --claude` (T-008)
- [ ] 6. Playwright connected — pending (T-008)
- [x] 7. Living Frontier repository created
- [x] 8. 28 specialist agent definitions generated
- [x] 9. 18 custom skills generated
- [x] 10. Project rules + Git governance established
- [ ] 11. Unreal vertical slice — Phase 1 (T-010–T-012)
- [~] 12. Nakama local server running ✓ · client auth + dedicated-server prototype pending (Phase 2, T-013)
- [ ] 13. Automated QA + CI — Phase 2
