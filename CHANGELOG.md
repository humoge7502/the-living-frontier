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

## Phase 2 authority + replication — 2026-12-25
- **Server exists.** Monolithic `Game` builds have `WITH_SERVER_CODE=1` but `IsRunningDedicatedServer()` is
  false, so `-server` creates no net driver. Launching the cooked exe as `"LandingBasin?Listen" -port=7777`
  does create a `GameNetDriver` and bind the port. That is the verified multiplayer path today; a true
  `LivingFrontierServer` target remains blocked by the Launcher installed build (no Win64 Server platform).
- **Server-authoritative gameplay.** Inventory moved from `TMap` to `TArray<FLFInventoryEntry>` (UHT rejects
  replicated maps) and replicates with `ReplicatedUsing`; scanner flag replicates; `ServerInteract` is a
  Server/Reliable/WithValidation RPC that re-traces on the server, so a client cannot pick the target actor or
  fake its distance; `Harvest`, `TryCraftScanner`, `AddResource`, `RemoveResource`, `GrantScanner` all refuse
  without authority.
- **Replicated actors.** `ALFResourceNode` charges replicate with an `OnRep` that applies depletion; creatures
  replicate with server-only AI (`Tick` early-returns clients); `ALFBlockoutGenerator` builds the basin on the
  server only, fixing the duplicate-spawn defect found on clients earlier the same day.
- **Verification harness.** `ALFAutoTestReporter` (replicated `AInfo`), spawned only under `-lfautotest`. Runs a
  server self-check through the shipped interaction gate and a client-side write-refusal check; the HUD shows
  the counters. Inert without the switch.
- **Evidence** (`Documentation/AUDITS/2026-12-25-phase2-authority-evidence.md`): server + 2 clients, 2 `Join
  succeeded`; server self-check 2 passed / 0 failed (out-of-range rejected, in-range accepted, `inventory 0 -> 1`);
  both clients refused a direct `AddResource(...,99)`; replicated counters advanced on both clients from server
  values only (`net mode 3`); reconnect produced a 3rd join and re-synced to current world state (tick 121).
- **Cook.** `Game/Config/DefaultGame.ini` adds `DirectoriesToAlwaysCook` for `/Game/Materials` and `/Game/Maps`;
  without it the cooker missed materials referenced by runtime `LoadObject` string paths.
- **Not done, not claimed:** dedicated-server target, Nakama↔game-session integration, persistence across
  restart, >2 concurrent clients, latency/packet-loss/load testing, and the human PIE feel pass.


## Phase 1 - server-authoritative health, damage and respawn (2026-12-26)
- `ALivingFrontierCharacter` now has replicated Health (100 max), a server-only TakeDamage() and a
  death -> respawn path (respawn at the basin spawn with full health; items kept while persistence
  already saves them). The predator's lunge deals 12 damage, so the attack is no longer just a shove.
- HUD shows "Health: N / 100".
- Self-check: damage 100 -> 90 (check 4) and lethal damage respawns at 100/100 (check 5) - the harness
  now reports "authority checks: 4 passed, 0 failed" instead of 2.
- Fixed a client-check race: `bClientWriteChecked` was latched before its pawn lookup, so a client
  whose first tick preceded pawn replication skipped the check forever ("1 of 2 clients reported").
- Verified two-client harness: 6/6 gates pass, authority checks 4/0.
