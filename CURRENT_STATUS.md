# CURRENT STATUS — THE LIVING FRONTIER

Last updated: 2026-12-25 (Phase 0 complete + Phase 1 project compiles). Single living source of truth.
No manufactured progress: unverified claims are marked as such.

## Machine (audited)
Core i7-240H (10c/16t) · 24 GB RAM · RTX 5050 Laptop **8 GB VRAM** · Windows 11.
Installed 2026-12-24/25: Blender 5.3.1 · VS 2022 Community (NativeDesktop+NativeGame, cl 19.44, SDK 26100, vswhere-registered) ·
Unreal Engine 5.7.4 at `C:\Users\shubh\Epic Games\UE_5.7` · Git+LFS · Docker · Claude Code + plugins/MCP below.

## What works (verified)
- Git repo (branch `feat/phase0-foundation`), Git LFS rules, secrets git-ignored (`.env` never committed).
- Repo skeleton + core docs + ADRs 0001–0003; Claude ecosystem: **28 agents, 18 skills, 8 rules, 7 commands**.
- **Local backend runs**: Postgres + Nakama both healthy, console HTTP 200, `001_init` migration applied.
- **Phase 1 playable slice (headless-verified)**: `LandingBasin` map + `ALivingFrontierGameMode` +
  `ALivingFrontierCharacter` (WASD/mouse move, Shift sprint, Space jump, E interact) +
  `ALFBlockoutGenerator` (seeded ground/rocks/trees/26 ferrite nodes) + `ALFResourceNode` harvest loop
  (3 charges, shrink, 20s respawn, on-screen inventory feedback) + 5 generated materials.
  Headless game run (-game -nullrhi, 75s): GameMode correct, basin spawned, `Bringing World ... up for play`, no crash.
  (Headless has no local player session, so possession/feel needs one interactive PIE pass by the owner.)
- **Creatures + crafting + day cycle (2026-12-25)**: `ALFGrazer` x4 (wander/graze/flee), `ALFPredator` x1
  (patrol/chase/lunge-knockback) with species materials; `ALFWorkbench` crafts the Survey Scanner
  (3x FerriteShard → 650cm interact range, spends via RemoveResource); `ALFDayCycle` sun-sweep + fog drift.
  Verified: build exit 0; headless run logs all creature spawns + `LFDayCycle active (sun=yes fog=yes)`, stable 75s.
- **HUD (2026-12-25)**: `ALFLandingHUD` + all-C++ UMG widget — Ferrite count, Scanner state, context interact
  prompt (shared `TraceInteractTarget()`), controls reminder. Build exit 0; headless run: world up for play
  (first run slow due to Slate font-atlas generation, then cached).
- **Phase 2 foundation (2026-12-25)**: character now `SetReplicates(true)` + replicate movement (editor build green);
  Nakama REST auth smoke **PASS** (`Tools/build-tools/nakama_smoke.py`: register/login returns token, local server);
  GitHub Actions CI added (`.github/workflows/ci.yml`, not yet pushed — no remote configured).
  **Blocker found:** `LivingFrontierServer` target fails *"Server targets are not currently supported from this
  engine distribution"* — launcher UE 5.7.4 needs its optional server-support download (GUI option in Launcher);
  interim dev path is editor-as-server (`UnrealEditor-Cmd -server`). Server Target.cs added for when support lands.
- **Unreal project compiles**: `LivingFrontier.uproject` (UE 5.7.4) + 8 modules (LFCore…LFUI) + Game/Editor Target.cs.
  Build (UBT, Win64 Development): **Result: Succeeded, exit 0** (2026-12-25). Headless editor smoke
  (`UnrealEditor-Cmd -run=CompileAllBlueprints -nullrhi`): **exit 0, 0 errors/warnings**.
- Claude-side integrations: `unreal-engine-skills-for-claude-code` plugin installed · Context7 MCP connected ·
  Playwright MCP registered in Claude Code (first-run health check timed out on npx download; warms up on next use).

## What is incomplete
- Phase 1 vertical slice not built yet: no map/content/gameplay code beyond module skeletons (next work).
- **Unreal MCP editor-side plugin absent in this 5.7.4 install** (`ModelContextProtocol`/`AllToolsets` not present under
  Engine/Plugins — verified by search). Claude-side plugin is installed; engine MCP needs the plugin from a later
  engine version or Epic's drop-in — do NOT add phantom plugins to the .uproject. Fallback: editor GUI normally.
- CI (GitHub Actions), hooks enforcement, monitoring: designed, not yet implemented.
- Nakama client auth + dedicated-server prototype: Phase 2 (server runs; no client connected yet).

## Failures encountered + fixes (evidence trail)
- Nakama compose: binary PATH, `migrate --database.address`, DSN user, 3.24 flag/name limits — fixed, healthy.
- VS first install: package download failures (0x8013153b) → partial install; passive-mode elevation refusal (5007);
  repaired via elevated `vs_installer modify` → cl 19.44 verified.
- UE build rules error: missing project Target.cs (fixed, committed); stale/incomplete `UE5Rules.dll` until the
  editor's first launch regenerated rules; Live-Coding lock from auto-launched bare editor (closed) → build green.

## Tested (2026-12-24/25)
Docker healthy + HTTP 200 + SQL migration row · ecosystem generator counts · Blender `--version` ·
`cl.exe` banner · `vswhere` VC registration · UBT build exit 0 · UnrealEditor-Cmd smoke exit 0.

## Performance / cost
No game perf numbers yet (empty project); first baseline due with the Phase 1 map (PERFORMANCE.md budgets).
Infrastructure cost so far: **$0** (local only).

## Next five tasks
1. Owner interactive PIE pass (feel/possession check) + first perf baseline on this laptop.
2. Real art replacing blockout primitives (Blender character/creature/environment pipeline + LOD/material QA).
3. Enhanced Input migration (legacy bindings work today; HUD shipped 2026-12-25).
4. Weather beyond day-cycle-lite (storms/precipitation) + spatial ambience audio (MetaSounds).
5. Phase 2: Nakama auth + dedicated server (2–10 players, authoritative movement/inventory/crafting).

## Installation checklist (8/13 complete, 2 partial — honest count)
- [x] 1. Unreal Engine 5.7.4 + Visual Studio 2022 C++ game-dev
- [x] 2. Git, Git LFS, Docker, Blender 5.3.1
- [x] 3. Epic Unreal Claude plugin (Claude-side installed)
- [ ] 4. Unreal MCP editor plugin — **absent in 5.7.4 install** (see above; not a login problem)
- [x] 5. Context7 connected
- [x] 6. Playwright MCP registered (first-run warm-up pending)
- [x] 7. Living Frontier repository
- [x] 8. 28 specialist agents · [x] 9. 18 skills · [x] 10. Rules + Git governance
- [~] 11. UE project compiles ✓ — vertical-slice map/gameplay next (Phase 1)
- [~] 12. Nakama server running ✓ — client auth + dedicated server prototype next (Phase 2)
- [ ] 13. Automated QA + CI — Phase 2
