# CHANGELOG

## Phase 0 — 2026-12-24
- Audited dev machine + toolchain (see CURRENT_STATUS.md).
- Initialised git repo (main) with Git LFS rules for UE/Blender binaries.
- Created repo skeleton: Game modules, Backend, Infrastructure, Tools, Tests, Documentation.
- Wrote core design/architecture docs and ADRs 0001–0003.
- Created 28 specialist agents, 18 skills, 8 rules, 7 studio commands under `.claude/`.
- Added local backend: docker-compose (PostgreSQL + Nakama, optional Redis profile), .env.example, initial migration stub.
- No game code yet — Unreal/VS/Blender installs pending (owner action).

## Phase 0 installs + first compile — 2026-12-25
- Installed Blender 5.3.1, VS 2022 Community (NativeDesktop+NativeGame; cl 19.44 verified), UE 5.7.4.
- Claude-side: unreal-engine-skills plugin installed, Context7 connected, Playwright MCP registered.
- `LivingFrontier.uproject` + 8 module skeletons + Target.cs files: **UBT build succeeded (exit 0)**;
  headless editor smoke (CompileAllBlueprints) exit 0, 0 errors/warnings.
- Known gap: `ModelContextProtocol`/`AllToolsets` engine plugins absent in 5.7.4 binary install — editor MCP
  pending a plugin/engine that ships them (documented in CURRENT_STATUS.md, not faked).

## Phase 1 vertical slice (blockout) — 2026-12-25
- C++: LivingFrontierCharacter (move/camera/sprint/jump/interact + inventory), LivingFrontierGameMode,
  LFResourceNode (harvest/deplete/respawn), LFBlockoutGenerator (seeded basin: ground, rocks, trees, 26 nodes).
- Config: DefaultInput.ini legacy bindings, DefaultEngine GameDefaultMap/GlobalDefaultGameMode.
- Generated via headless Python: 5 materials + /Game/Maps/LandingBasin (sun, skylight, generator, PlayerStart).
- Verified: UBT build exit 0; headless -game run 75s stable ("Bringing World up for play", basin spawned).
- Pending owner: interactive PIE feel pass; then creatures, crafting completion, weather/audio, real art. Phase 2 = Nakama auth + dedicated server.

## Creatures, crafting, day cycle — 2026-12-25
- LFAI: LFCreature base (wander/flee/chase steering) + Grazer (passive) + Predator (chase + lunge knockback).
- LFWorkbench: 3x FerriteShard → Survey Scanner (interact range 350→650cm); character RemoveResource/HasScanner.
- LFDayCycle: sun pitch sweep + warm tint + fog density drift; M_Grazer/M_Predator materials generated.
- Verified: build exit 0; headless run logs 4 grazer + 1 predator spawns, day cycle active, stable 75s.

## HUD — 2026-12-25
- ALFLandingHUD + ULFGameHUDWidget (all-C++ UMG): Ferrite count, Scanner state, interact prompt via shared trace, controls help.
- Verified: build exit 0; headless -game run reached "Bringing World up for play" (slow first init = Slate font atlas generation).

## Phase 2 foundation — 2026-12-25
- Character replication enabled (SetReplicates + replicate movement); editor build green after change.
- Nakama REST auth smoke PASS (Tools/build-tools/nakama_smoke.py, token issued by local server).
- LivingFrontierServer.Target.cs added; build blocked by engine distribution (launcher UE lacks Server-target
  support until optional download) — documented with editor-as-server interim path.
- GitHub Actions CI workflow added (backend config + generator + secret scan; UE job on self-hosted runner, disabled until one exists).
