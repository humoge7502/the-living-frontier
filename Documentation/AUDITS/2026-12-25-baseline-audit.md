# BASELINE AUDIT — 2026-12-25

Evidence-based audit of the existing repository at the start of the autonomous execution mission.
Method: direct inspection of files, builds and running services on this machine. No claim below
is taken from a prior report without re-verification.

## 1. Repository state (verified)

| Item | Value |
|---|---|
| Working directory | `C:\Users\shubh\game` |
| Branch | `feat/phase0-foundation` |
| HEAD | `0b6ac2bf04e0e7ff245f79a139025088406fdc6e` (matches reported `0b6ac2b`) |
| Commits | 9 |
| Remotes | none (no push possible; CI workflow exists but is not running) |
| Working tree | clean at audit start |
| Tracked files | 189 |
| Git LFS objects | 8 (1 `.umap`, 7 `.uasset`) — real binaries present, not pointers |
| Checkpoint tag | `checkpoint-pre-phase2-audit` → `0b6ac2b` |
| Other branches | none |

Commit history: `4c425f7` Phase 0 → `2e3be79`/`a3d1d6f` project + targets → `e867337` installs →
`6a55c73` registry → `6799d8a` Phase 1 blockout → `dbe7753` creatures/crafting/day cycle →
`c05a0fd` HUD → `0b6ac2b` Phase 2 foundation.

## 2. What exists (actual counts)

| Area | Reality |
|---|---|
| Unreal project | `Game/LivingFrontier.uproject`, `EngineAssociation` 5.7, 8 runtime modules |
| C++ source | 1,644 lines total across `.h/.cpp/.cs` (small but real) |
| Gameplay code | `ALivingFrontierGameMode`, `ALivingFrontierCharacter`, `ALFResourceNode`, `ALFWorkbench`, `ALFLandingHUD`, `ULFGameHUDWidget`, `ALFBlockoutGenerator`, `ALFDayCycle`, `ALFCreature`/`ALFGrazer`/`ALFPredator` |
| Modules that are pure skeletons | `LFCore`, `LFCharacters`, `LFNetworking`, `LFEconomy`, `LFUI` (only `StartupModule` log) |
| Content | 1 map (`/Game/Maps/LandingBasin`), 7 constant-colour materials |
| Claude ecosystem | 28 agents, 18 skills, 8 rules, 7 commands — counts verified |
| Docs | 13 markdown + 3 ADRs; `TASK_REGISTRY.md` is stale (e.g. T-011/T-012 still `todo` though Phase 1 code landed) |
| Backend | Docker compose: PostgreSQL 16 + Nakama 3.24.0, both **healthy**; `001_init.sql` applied (`lf_schema_meta` row `001_init`) |
| CI | `.github/workflows/ci.yml` — backend checks runnable; `unreal-build` job disabled with `if: false` |
| Tests | none automated except `Tools/build-tools/nakama_smoke.py` |

## 3. Builds and tests re-run (evidence)

| Check | Result |
|---|---|
| `Build.bat LivingFrontierEditor Win64 Development` (incremental) | `Result: Succeeded` (up to date) |
| `Build.bat LivingFrontierEditor ... -Rebuild` (clean) | `Result: Succeeded`, exit 0, 186.96 s, 56 actions |
| `Build.bat LivingFrontierServer Win64 Development` | **Failed**: `Server targets are not currently supported from this engine distribution.` (UBT `UEBuildTarget.cs:1298`) |
| `Build.bat LivingFrontier Win64 Development` (monolithic Game target) | **Failed** — 5 compile errors (below) |
| `python Tools/build-tools/nakama_smoke.py` | `NAKAMA_AUTH_SMOKE: PASS status=200 token_present=True user_id_present=False` |
| Postgres check | `lf_schema_meta` has `001_init`; Nakama HTTP 200 |
| Last headless run log (`Game/Saved/Logs/LivingFrontier.log`, 01:17–01:19) | Map loaded, `LivingFrontierGameMode`, 4 grazers + 1 predator spawned, day cycle active; log ends 33 s after map load (not a 75 s soak) |

### Game-target compile errors (blocking non-editor executables)

```
LFWorld/Private/LFBlockoutGenerator.cpp(83,10): error C2039: 'SetActorLabel': is not a member of 'ALFResourceNode'
... (94, 106, 115, 145: same for ALFWorkbench, ALFGrazer, ALFPredator, AStaticMeshActor)
LFWorld/Private/LFDayCycle.cpp(47,48): error C2039: 'GetComponent': is not a member of 'ADirectionalLight'
```

Root causes verified in engine source:
- `AActor::SetActorLabel` is implemented only in `ActorEditor.cpp`, which is wrapped in
  `#if WITH_EDITOR … #endif`; the declaration in `Actor.h` is not usable from a `Game` target
  (`WITH_EDITOR=0`).
- `ADirectionalLight::GetComponent()` and `AExponentialHeightFog::GetComponent()` exist only
  under `#if WITH_EDITORONLY_DATA` (`DirectionalLight.h`, `ExponentialHeightFog.h`).
  `ADirectionalLight` inherits `ALight::GetLightComponent()`, which is available in all targets;
  `AExponentialHeightFog::Component` is a `private` UPROPERTY (reachable via reflection/`FindComponentByClass`
  or by caching the component in BeginPlay via `GetComponents`).

So the Editor target builds, but the only non-editor (monolithic server-capable) target does not.
This is a real, fixable code defect that was not previously recorded.

## 4. Dedicated-server blocker (exact)

- The installed UE 5.7.4 is an Epic Games Launcher **installed build**
  (`Engine/Build/InstalledBuild.txt` exists, 6 bytes).
- `Engine/Config/BaseEngine.ini` `[InstalledPlatforms]` lists only `Editor` and `Game` entries
  for `Win64`; there is **no** `PlatformType="Server"` entry.
- UBT therefore rejects `LivingFrontierServer` (`TargetType.Server`) before compiling:
  `InstalledPlatformInfo.IsValid(...)` returns false → `"Server targets are not currently supported
  from this engine distribution."` (`UEBuildTarget.cs:1292-1306`, `InstalledPlatformInfo.cs`).
- Consequence: the optional Epic Launcher "server support" download is the supported fix for an
  actual `UnrealServer-Win64` target; that is an owner-side Launcher GUI download (network + account),
  not something this session can perform or verify without it.
- **Available alternative without the Launcher download**: a `TargetType.Game` monolithic target
  (`LivingFrontier`, `UE_GAME=1`, `WITH_SERVER_CODE=1` because `bWithServerCode` defaults to
  `Type != Client`). It is permitted by the installed-build rules and can be compiled locally.
  A Game build can run as a listen server / host (`-server` switch sets `IsRunningDedicatedServer()` via
  `StaticDedicatedServerCheck()`; `?listen` URL option opens a listen server) but it is **not** a
  headless server-only executable — it still contains client code. It is the correct Phase 2
  development path until the Launcher server component is installed.
- Editor-as-server fallback: `UnrealEditor-Cmd.exe <uproject> <map> -server -nullrhi -NoSound`
  (editor processes treat `-server` as dedicated mode, `IsRunningDedicatedServer()` true).
- No `UnrealServer-*` binaries exist in `Engine/Binaries/Win64`; no `Server` target rule ships
  in the installed engine (`Engine/Source/UnrealGame.Target.cs`, `UnrealEditor.Target.cs` only).

## 5. Machine (re-measured)

- Intel Core 7 240H (16 logical), 24 GB RAM (`TotalPhysicalMemory` 25,466,822,656 bytes), ~6 GB free at audit.
- NVIDIA GeForce RTX 5050 Laptop GPU, 8151 MiB VRAM (`nvidia-smi`).
- ~727 GB free disk on `C:`.
- Pagefile 24 GB allocated, ~3.6 GB in use.
- Earlier Game-target build hit UBA memory kill at ~49–50 GB commit (UBA memory-limit setting on a
  24 GB machine) — large monolithic builds need reduced parallelism (`-MaxParallelActions` small or
  `-NoUBA`), otherwise they thrash.

## 6. Discrepancies vs prior report

1. `LivingFrontier` Game target does **not** compile (5 errors) — was not reported.
2. `CURRENT_STATUS.md` says headless run was "stable 75s", but the last log ends ~33 s after map load
   (and shows only startup lines; acceptable as a startup smoke but not a soak).
3. `nakama_smoke.py` prints `user_id_present=False` because the Nakama v2 response puts `user` at the
   top level only in older versions; the account endpoint (`/v2/account`) does return `user.id`.
   The smoke still passes on token presence; the field check is stale.
4. `README.md` still claims "Phase 0 — no playable game exists" and "Missing: Unreal Engine 5,
   Visual Studio, Blender"; `PRODUCTION_ROADMAP.md` says "Current phase: 0"; `KNOWN_ISSUES.md` still
   lists UE/VS/Blender as missing. These are stale docs.
5. `TASK_REGISTRY.md` marks T-011/T-012 `todo` although Phase 1 blockout code exists; T-013 says
   "doing" but only a Server target file + smoke exist (no multi-client test).
6. `LFCreature` is driven by `GetFirstPlayerController()` (single-player assumption); no replication
   flags on creatures; inventory/ crafting are local-only; resource node harvest has no authority check.
7. CI `unreal-build` job is disabled with `if: false`; no tests directory content (`Tests/*` are
   `.gitkeep` only).

## 7. What is not verified

- Interactive PIE possession/feel (headless has no local player session) — needs an interactive run.
- Actual meshes/visuals: everything is engine basic-shape cubes/cones/spheres with constant-colour
  materials. No character, creature, terrain or environment art exists.
- Any multiplayer session (two clients) has never been run.
- Audio, animation, UI beyond the minimal HUD, missions, persistence, economy, settlements —
  none implemented.
