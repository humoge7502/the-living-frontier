# 2026-12-28 - One-command build helper, build/run + contributing docs, and stale release-doc corrections

## Why

`Tools/build-tools/multiplayer_harness.ps1` tells the operator to build the Game target first with
`Tools/build-tools/build.ps1`, but that script **did not exist**. Builds therefore relied on
remembering a long `cmd /c` line with the engine path, the project path and the process-lock rules.
The README also still claimed "no persistence yet", and two known-issue rows were stale
(KI-010 already fixed in code; KI-028 still said chat had no archive).

## What changed

### `Tools/build-tools/build.ps1` (new)

- Parameters: `-Target Editor|Game|Both` (default `Both`), `-EngineDir` (default
  `C:\Users\shubh\Epic Games\UE_5.7`), `-AllowWhileRunning`, `-TimeoutSeconds` (default 1200).
- Builds `LivingFrontierEditor` and/or `LivingFrontier` (Win64 Development) through Build.bat with
  `-WaitMutex -NoHotReload`, writing `.git\build_<target>.log` and printing the last
  `Result:` / `Total execution time` / error lines.
- **Process guard**: exits 2 without building while `LivingFrontier`, `UnrealEditor-Cmd`, `cl` or
  `link` is running (running game locks the exe; a concurrent build fights over intermediates).
- Uses a per-target `.cmd` shim (engine path contains spaces; `cmd /c` quote handling through
  `Start-Process` was mangled in the first test) and records the exit code in
  `.git\build_<target>.exit`, because `Start-Process -PassThru` did not expose `ExitCode` under
  Windows PowerShell 5.1.
- Exits non-zero if any target fails, times out, or its exit code cannot be read; prints the game
  executable path and timestamp.

### Documentation

- `BUILD_AND_RUN.md` (new, root): prerequisites, backend start/restart, one-command build and raw
  equivalent, harness, backend suites (default vs `--world` fresh-stack rule), ops report,
  packaging + packaged verification commands, CI jobs and their limits, troubleshooting table,
  and the dedicated-server blocker (KI-007).
- `CONTRIBUTING.md` (new, root): shared-working-tree rules (two agents in this checkout; explicit
  staging; never reset others' work; untracked audits preserved), server-authority and backend
  authorization rules, no-secret/no-spend/asset-licence rules, change workflow, testing and
  evidence rules, scope guidance, and a documentation map.
- `README.md`: replaced the stale status block ("Phase 2 in progress ... no persistence yet") with
  the current verified state (listen-server vertical slice; 2/5/10 real clients 26/26 gates;
  account login, characters, persistence, missions, trade, chat archive, world events, medkit;
  blockout visuals; no dedicated-server target; package not tested on a clean machine). Added a
  "Build and run the game" section pointing at `BUILD_AND_RUN.md` and `build.ps1`. Checklist
  heading now points at `CURRENT_STATUS.md` instead of claiming "0/13".
- `Documentation/KNOWN_ISSUES.md`: moved **KI-010** to Resolved (constructors assign
  `bReplicates = true` directly since a072a13; `SetReplicates(` no longer appears under
  `Game/Source`; recent 2026-12-28 package/cook logs contain 0 occurrences of the warning).
  Rewrote **KI-028**: chat is now archived by the backend (T-077) and the operator can review it
  read-only (T-082); it remains open for missing private/party/guild channels, mute/report/block
  and moderation actions, and for the length/rate-only content filter.

## Verification (executed 2026-12-28)

1. **Script parse**: `[System.Management.Automation.Language.Parser]::ParseFile` on
   `Tools\build-tools\build.ps1` -> 0 errors.
2. **First shim run (Both)** uncovered and fixed two helper bugs (quoted `cmd /c` path split after
   `C:\Users\shubh\Epic`; then `echo 0>file` parsed as handle redirection and the exit code could
   not be read). During that run the build logs already showed `Result: Succeeded` for both
   targets (Editor 103.28 s on that first run, Game `Target is up to date` 44.94 s), but the
   helper wrongly reported FAILED; the exit-code handoff was fixed.
3. **Final run (Both)** on a quiet machine (`Get-Process LivingFrontier,UnrealEditor-Cmd,cl,link`
   = 0):
   - `LivingFrontierEditor` -> `Target is up to date`, `Result: Succeeded`, 1.21 s, exit 0
   - `LivingFrontier` -> `Target is up to date`, `Result: Succeeded`, 1.11 s, exit 0
   - script exit code 0; `.git\build_LivingFrontier.exit` = `0`,
     `.git\build_LivingFrontierEditor.exit` = `0`; game exe last written 2026-12-28 19:44:16
   - (The 103 s editor rebuild earlier in the same round also ended `Result: Succeeded`, so the
     helper has been exercised on both a real rebuild and an up-to-date target.)
4. **Process guard**: the helper was run while the other agent's harness was active
   (`LivingFrontier x3`) and returned exit 2 with
   `Build skipped: processes are running (LivingFrontier x3) ...` without building.
5. **Error path**: `-EngineDir C:\nonexistent-ue` -> clear error
   `Unreal Build.bat not found: ...` and exit 1.
6. **Docs check**: `git diff --stat README.md` = 20 insertions / 6 deletions (no whole-file
   rewrite); `KNOWN_ISSUES.md` diff = 2 insertions / 2 deletions (KI-028 replaced, KI-010 moved).

No engine source code changed in this task; the Editor/Game binaries are the same as before
(`Result: Succeeded`). The helper is a tooling addition and is not yet invoked by CI.

## Limits / remaining gaps

- The `unreal-build` CI job is still disabled (`if: false`, needs a self-hosted UE runner); the
  helper was only run locally on this machine. GitHub Actions backend jobs were not run from this
  machine either (validated locally on an isolated stack earlier).
- `BUILD_AND_RUN.md` names the engine path of this development machine; other machines must pass
  `-EngineDir` or edit the default. `-AllowWhileRunning` is an escape hatch, not a guarantee.
- Several required document names from the directive are covered by differently named files in
  this repo (e.g. `CURRENT_STATUS.md` for project status, `Documentation/TESTING.md` /
  `PERFORMANCE.md` / `SECURITY.md` for the report names, `ASSET_LICENCES.md` spelling); this
  round added `BUILD_AND_RUN.md` and `CONTRIBUTING.md` and maps the rest in `CONTRIBUTING.md`
  rather than renaming or duplicating existing docs.
- Process guard blocks on `UnrealEditor-Cmd`/`cl`/`link` too, so it waits out a concurrent
  agent's build (by design; use `-AllowWhileRunning` only when safe).
- The other agent's concurrent commits (T-087..T-090: harness join-wait, 10/15-client runs and
  the 25-client attempt) are not mine and are not re-verified here.
