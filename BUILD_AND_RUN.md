# BUILD AND RUN — THE LIVING FRONTIER

How to build, run, test and package the current Windows PC vertical slice. For what is actually
implemented and verified see [CURRENT_STATUS.md](CURRENT_STATUS.md); for open defects see
[Documentation/KNOWN_ISSUES.md](Documentation/KNOWN_ISSUES.md); for the current backlog see
[Documentation/TASK_REGISTRY.md](Documentation/TASK_REGISTRY.md). Ownership and change rules:
[CONTRIBUTING.md](CONTRIBUTING.md).

## Prerequisites (verified on the development machine, 2026-12-28)

- **Unreal Engine 5.7.4** — `C:\Users\shubh\Epic Games\UE_5.7` (launcher build; it has **no Win64
  Server target** — see KI-007. Co-op uses a listen server inside the Game target.)
- **Visual Studio 2022** Community with the C++ game-development workload (cl 19.44, Windows SDK 26100)
- **Docker Desktop** — `docker-compose.yml` runs Nakama 3.24.0 + PostgreSQL 16
- **Node.js** 22+ (verified on 26.15.1) for backend suites and the ops report
- **PowerShell** 5.1+ for the build, harness and packaging scripts
- Dev machine: Core 7 240H (10 cores / 16 threads), 24 GB RAM, RTX 5050 Laptop (8 GB VRAM)

The project: `Game\LivingFrontier.uproject`. Engine modules: LFCore, LFGameplay, LFCharacters,
LFWorld, LFNetworking, LFEconomy, LFAI, LFUI.

## 1. Backend (local Docker stack)

```powershell
Copy-Item .env.example .env        # dev-only placeholder credentials; never commit .env
docker compose up -d --wait
docker compose ps                  # expect postgres and nakama healthy
Invoke-WebRequest http://127.0.0.1:7350/healthcheck -UseBasicParsing | Select-Object StatusCode
```

- Nakama console: <http://127.0.0.1:7351> (credentials in `.env`).
- After editing `Backend/nakama/index.js`:

  ```powershell
  node --check Backend\nakama\index.js
  docker compose restart nakama      # wait ~15 s, then re-check /healthcheck
  ```

- Stop without deleting data: `docker compose down`. Adding `-v` **drops the volumes** (all
  accounts, characters and the world document) — only do that on a disposable stack.

## 2. Build the game (one command)

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1
```

Builds `LivingFrontierEditor` and then `LivingFrontier` (Win64 Development), writing each
output to `.git\build_<target>.log` and printing the last result/time lines. Exit code 0 means
both targets succeeded. Parameters:

| Parameter | Meaning |
|---|---|
| `-Target Editor` / `Game` / `Both` | Which target(s) to build (default `Both`) |
| `-EngineDir <path>` | Unreal root if it is not the default above |
| `-AllowWhileRunning` | Build even if game/build processes are present |
| `-TimeoutSeconds <n>` | Per-target timeout (default 1200) |

The script **skips with exit code 2** when `LivingFrontier`, `UnrealEditor-Cmd`, `cl` or `link`
processes are running, because a running game locks `LivingFrontier.exe` and a concurrent build
fights over intermediates. The editor target is needed for PIE and for packaging; the Game
target produces `Game\Binaries\Win64\LivingFrontier.exe`, which the multiplayer harness and the
game run directly. Reference timings on 2026-12-28: a full editor rebuild 243 s; incremental
Game target 52 s (machine shared with another agent).

Equivalent raw command if you need to bypass the helper:

```powershell
cmd /c '"C:\Users\shubh\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" LivingFrontierEditor Win64 Development -Project="C:\Users\shubh\game\Game\LivingFrontier.uproject" -WaitMutex -NoHotReload'
```

If UBT reports "Target is up to date", check the executable's timestamp against the source you
changed — a concurrent build may already have linked it. A real UBT `Result: Succeeded` with
`error C`/`error LNK` lines absent is the build gate; a non-zero exit or `error C`/`error LNK`
means fix and rebuild.

## 3. Run a multiplayer session (local)

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\multiplayer_harness.ps1 `
  -ClientCount 2 -RunSeconds 100 -ReportPath "C:\Users\shubh\game\.git\harness_rXX.md"
```

- Launches one listen-server game process plus `-ClientCount` independent game clients from
  `Game\Binaries\Win64\LivingFrontier.exe`, starting a fresh session, waiting for every client
  to join, then timing the run.
- The report is a Markdown PASS/FAIL table of the harness gates (26 gates at the time of
  writing: join/replication, authority, inventory write refusals, RPC probes, trade, chat,
  panels, event announcement, and the rest). Server and client logs stay under
  `Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\`.
- It stops every `LivingFrontier` process when it starts and when it finishes — **do not run it
  while another agent's harness or build is active on the same machine**.
- Measured 2026-12-28: 2-client, 5-client and 10-client 100 s runs passed **26/26** gates with
  authority 11/0 (T-087, T-088; see `Documentation/AUDITS/` for the reports). That is evidence
  for one listen-server session with a small number of real processes, not for MMO scale.
- Deterministic event timing: `-lfautotest` sessions use the default world-event schedule (first
  event ~45 s) and ignore the persisted event snapshot, so event gates are repeatable.

## 3b. Soak test (stability / memory / DB growth)

For long-duration stability evidence (Phase 19), run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30
```

It launches a listen server plus `-ClientCount` clients, samples working set/private bytes/server
log size every `-SampleSeconds`, records PostgreSQL size and row-count deltas, counts fatal
errors and ensures, and writes `Documentation/AUDITS/<date>-soak-<minutes>m.md` (+ `.csv`). Exit
code 0 only when the session ran its full length with zero fatal lines. It stops every
`LivingFrontier` process at start and at the end - do not overlap it with the harness or a build.
It is not a gameplay gate (use the harness for that) and `-nullrhi` numbers are not GPU figures.

## 4. Backend test suites

With the dev stack running (throwaway dev accounts only):

```powershell
node Tests/run_backend_suites.mjs
```

Runs persistence, economy, trade, characters, missions and the authorization probe (123 checks
at the time of writing) and exits non-zero on any failure. It does not write the world or chat
documents.

`--world` additionally runs the world-persistence, world-event and chat-archive suites. **These
expect a fresh world document and mutate it**, so run them only against a disposable stack —
the `backend-integration` CI job does this (`docker compose up -d --wait` with `.env.example`,
`node Tests/run_backend_suites.mjs --world`, then `docker compose down -v`). For a local
throwaway copy use a separate compose project name (`-p <name>`) with its own volumes, or tear
the stack down with `down -v` afterwards.

Read-only operator audit (economy balances, trades, transfers, audit rows, chat archive):

```powershell
node Tools\build-tools\ops_report.mjs            # prints Markdown to stdout
node Tools\build-tools\ops_report.mjs --limit 20 --out .git\ops.md
```

## 5. Package the Windows build

First move the previous package out of the way (keep it as a rollback):

```powershell
Rename-Item Dist\Windows "Windows_<date>_<HHMM>_prev"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\package_windows.ps1
```

`package_windows.ps1` runs UAT BuildCookRun (Win64 Development cook + stage + pak + archive)
into `Dist\Windows`; it prints `BUILD SUCCESSFUL` / `AutomationTool exiting with ExitCode=0`
on success. A cook can take 15+ minutes after code changes. Package sizes are roughly 830 MB.
The top-level `Dist\Windows\LivingFrontier.exe` is a bootstrap; the real process is
`Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe`.

Verify the package (use unique `-abslog` paths; stop the headless process yourself once the
run has shown its final markers):

```powershell
# Account E2E: real sign-in, character list/create/select, session handed to the server, save verified
Dist\Windows\LivingFrontier.exe "LandingBasin" -lfaccounttest=<email>:<password> -nullrhi -unattended -nosound -windowed -ResX=640 -ResY=480 -log -abslog=.git\pkg_account.log
#   -> log contains "LF AccountTest: RESULT PASS"

# Headless self-check: position guard, authority checks (11/0 + Field Medkit check 12),
# world restore, missions, build/demolish self-checks, event announcement at ~45 s
Dist\Windows\LivingFrontier.exe /Game/Maps/LandingBasin -nullrhi -unattended -nosplash -nosound -nop4 -lfautotest -log -abslog=.git\pkg_headless.log

# Visual capture: five 1280x720 full-frame PNGs into Dist\Windows\LivingFrontier\Saved\Screenshots\Windows, exits 0
# (-ResX/-ResY are required: without them the windowed capture comes out letterboxed - KI-044)
Dist\Windows\LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -ResX=1280 -ResY=720 -unattended -nosplash -log -abslog=.git\pkg_visualqa.log
```

See the latest `Documentation/AUDITS/2026-12-28-packaged-refresh-*.md` for what those runs
printed. The package has **not** been tested on a clean machine — see KI-007 and
`Documentation/RELEASE_CHECKLIST.md`.

## 6. CI

`.github/workflows/ci.yml` has three jobs:

- `backend-config` — compose config check (with `.env.example`), Claude ecosystem generation, secret-pattern scan
- `backend-integration` — ephemeral Nakama + PostgreSQL, `node Tests/run_backend_suites.mjs --world`, logs on failure, always tears down with `down -v`
- `unreal-build` — present but disabled (`if: false`); it needs a self-hosted Windows runner with UE 5.7 + VS 2022

The backend jobs were validated locally on an isolated stack (see the backend CI audit) but
the workflow itself has not been executed on GitHub from this machine. There is no CI runner
for C++ in this environment.

## 7. Troubleshooting

| Symptom | Cause / action |
|---|---|
| `build.ps1` exits 2 | A game/build process is running (locked exe or concurrent build). Wait and rerun. |
| `error LNK1104` cannot open `LivingFrontier.exe` | The game is still running; stop it (the harness lists/kills by command line). |
| UBT says `Target is up to date` | Confirm the exe timestamp changed with your edit; another build may have linked it. |
| Harness gate fails on an old result | It grades logs written by this run — make sure no other harness was running and that logs are fresh. |
| `--world` suite fails its first check | The world document is not fresh; use a disposable stack (`down -v`). Never against shared dev data. |
| `LF Chat: archive offline` | Nakama is down/unreachable; chat still works live but is not archived. |
| world event gate not announced in `-lfautotest` | `-lfautotest` ignores the persisted event schedule and uses the default 45 s first event. |
| Cook/package fails with locked files | Stop all `LivingFrontier`/`UnrealEditor-Cmd` processes and retry on a quiet machine. |

Known external blocker: **no dedicated-server target** in this launcher UE install (KI-007). Co-op
runs as a listen server in `LivingFrontier.exe`; all harness and packaging evidence above is for
that configuration.

## 8. Art pipeline (terrain, textures, meshes, map)

All environment art is generated from source in the repo (no third-party assets):

```bash
# 1. Tiling ground textures (stdlib Python, ~10 s) -> Art/Source/textures/T_Regolith_BC.png + _N.png
python Art/Source/generate_textures.py
# 2. Authored meshes (Blender 5.3 headless, ~12 s) -> Art/Source/fbx/*.fbx (incl. SM_BasinTerrain)
"/c/Program Files/Blender Foundation/Blender 5.3/blender.exe" --background --python Art/Source/generate_assets.py
# 3. Import meshes + textures (full editor, ~60 s) — MUST use -ExecutePythonScript, not -run=pythonscript
UnrealEditor-Cmd.exe Game/LivingFrontier.uproject -ExecutePythonScript=Art/Source/import_assets.py -unattended -nop4 -nosplash -nullrhi
# 4. Rebuild LandingBasin.umap (environment actors, M_Terrain, LF_Terrain, ground material)
UnrealEditor-Cmd.exe Game/LivingFrontier.uproject -run=pythonscript -script=Tools/world-generator/make_landing_basin.py -unattended -nullrhi -NoSound
# 5. Rebuild the Game/Editor targets, then COOK — the dev exe reads Game/Saved/Cooked/Windows,
#    so map/mesh/texture edits do not reach it until a cook (the old cooked map was the cause of
#    the 2026-12-30 17/27 harness runs where pawns fell through a world with no terrain):
UnrealEditor-Cmd.exe Game/LivingFrontier.uproject -run=Cook -TargetPlatform=Windows -unattended -nullrhi -NoSound
```

Notes: `SM_BasinTerrain` uses complex-as-simple collision (`import_assets.py` sets
`CTF_UseComplexAsSimple` + `allow_cpu_access`; every other mesh keeps the BOX collider, KI-024).
Because the terrain's 12.8 MB collision bulk data loads asynchronously on a cooked build,
`ALFBlockoutGenerator` spawns a hidden 40 m spawn-pad collider at Z=0 so the pawn holds at spawn
until the terrain collider is resident (without it: one recovery log per start). Visual check:
`Game/Binaries/Win64/LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -ResX=1280 -ResY=720 -unattended -nosplash -sound` (or `-game` on `UnrealEditor-Cmd` for uncooked iteration, ~40 s) writes `LFQA_01..05_*.png`. Known visual debt: KI-011, KI-043.
