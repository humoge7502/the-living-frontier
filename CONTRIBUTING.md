# CONTRIBUTING — THE LIVING FRONTIER

Working rules for anyone (human or agent) changing this repository. They describe how the
project is built today; where a rule is not yet enforced by tooling that is stated rather than
assumed. Start with [README.md](README.md), [CURRENT_STATUS.md](CURRENT_STATUS.md),
[BUILD_AND_RUN.md](BUILD_AND_RUN.md) and [Documentation/KNOWN_ISSUES.md](Documentation/KNOWN_ISSUES.md).

## Ownership and the shared working tree

- The repository is developed on `feat/phase0-foundation` (never commit directly to `main`).
- More than one agent works in this **same checkout at the same time**. Before every edit:
  run `git status` and `git log -3`; identify files another agent is currently editing (the
  harness, the auto-test reporter and backend `index.js` are frequent shared files) and leave
  them alone. Re-check immediately before staging and committing.
- Stage **explicit paths**, never `git add -A` / `git add .` — untracked audit files and the
  other agent's work-in-progress live in the same tree. If a file contains both agents' hunks,
  split the diff and stage only your hunks (`git apply --cached`), and never rewrite or reset
  someone else's commit.
- Untracked `Documentation/AUDITS/2026-12-*` files are evidence, not garbage: never delete them.
- Do not run destructive or irreversible operations (force push, dropping Docker volumes of the
  dev stack, deleting `Dist` backups, resetting history). Back up before replacing a package.
- Do not start a build or harness while any `LivingFrontier`, `UnrealEditor-Cmd`, `cl` or `link`
  process is running. `Tools\build-tools\build.ps1` refuses (exit 2) in that case; wait.

## Non-negotiables

- **Server authority.** Inventory, resources, credits, XP, levels, mission completion, building
  placement/demolition, trades, world state and chat are decided on the server (listen-server
  host / game mode). Clients send requests; every server RPC validates ownership, range, cost,
  state and payload. Never add a path where a client value is trusted or where a client
  replicates state back to the server.
- **Backend authorization.** World-session RPCs (`lf_save_world`/`lf_load_world`), the chat
  archive and the account bridges are restricted to the world server account (ACL pattern in
  `Backend/nakama/index.js`, audited in T-049/T-077). New RPCs validate payloads and callers.
- **No secrets in git.** `.env` is local only; `.env.example` holds dev placeholders. Scan your
  diff for keys/tokens/passwords before committing.
- **Zero budget.** No paid services, APIs, hosting, assets or subscriptions. Only free,
  properly licensed or original assets — record provenance in `Documentation/ASSET_LICENCES.md`.
- **Honesty.** Do not claim a feature, test, player count or performance number you did not
  execute and observe. Record limits and failures in the audit; leave the known issue open
  until there is evidence that closes it.

## Change workflow

1. **Inspect** — read the relevant architecture/design doc and existing code before changing it.
   Read [Documentation/TASK_REGISTRY.md](Documentation/TASK_REGISTRY.md) for open work and
   [Documentation/KNOWN_ISSUES.md](Documentation/KNOWN_ISSUES.md) for known defects.
2. **Implement** the smallest complete change that satisfies the acceptance criteria. Follow
   `.claude/rules/` (`cpp-standards.md`, `networking.md`, `security.md`, `testing.md`,
   `architecture.md`, `performance.md`, `blueprint-standards.md`, `asset-standards.md`).
3. **Build** — `powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\build.ps1`
   (Editor and Game targets; the script logs to `.git\build_*.log` and exits 0 on success).
4. **Test the affected behaviour**, not just the build:
   - multiplayer/session/replication changes → `Tools\build-tools\multiplayer_harness.ps1` (26 gates);
   - backend changes → `node Tests/run_backend_suites.mjs` on the dev stack, `--world` only on a
     disposable/fresh stack, and `node --check Backend\nakama\index.js` before restarting Nakama;
   - packaged/release-relevant changes → `Tools\build-tools\package_windows.ps1` and the packaged
     account E2E, headless self-check and visual capture described in `BUILD_AND_RUN.md`;
   - never run `nakama_world_smoke.mjs` / `--world` against the shared dev stack: it rewrites the
     world document.
5. **Document the evidence** — add or update a dated file in `Documentation/AUDITS/` with the
   exact commands, log markers, numbers and limits; correct `KNOWN_ISSUES.md` if a known defect
   is fixed or its limits changed.
6. **Checkpoint** — commit with a conventional message (`feat:`, `fix:`, `docs:`, `test:`,
   `tools:`, `chore:`) and stage only your files. Record the change as one row in
   `Documentation/TASK_REGISTRY.md` and a line in `CHANGELOG.md`. **Pick the task id at edit time**:
   ids are shared — take the first free `T-0NN` by scanning the registry; never assume the next
   number in sequence is free. If you add docs after an earlier commit, one commit for the code
   and a follow-up docs commit (or an amend of your own tip commit only after confirming it is
   yours) is fine.
7. **Re-check the tree** (`git status`, `git log -3`, `Get-Process LivingFrontier`) before
   reporting, so the report states what actually landed.

## Testing rules

- Tests must be executed, not described. A green build is not a green game.
- Do not disable, skip or weaken a failing test to get green. Fix the behaviour or report the
  failure and its cause.
- Fresh state matters: the world/event/chat backend suites assume a fresh world document; the
  harness expects no concurrent game processes and no stale log files.
- Evidence belongs in the audit file (numbers, log strings, timestamps); keep the claim no
  larger than the evidence (a 2/5/10-client listen-server run is not an MMO scale proof).
- Automated UI checks use the simulated-key reporter probes; they verify the panel open/close
  path, not a human's visual judgement. Visual capture (`-lfvisualqa`) produces five 640×480
  screenshots; inspect them and describe what you saw or measured.

## Scope guidance

The game is a Windows PC sci-fi exploration / survival / civilization-building vertical slice.
Priority is a small, stable, genuinely multiplayer, persistent experience over a wide list of
features. Before adding a system, prefer finishing/polishing what exists (see the roadmap in
`Documentation/PRODUCTION_ROADMAP.md` and the backlog in `CURRENT_STATUS.md`). Do not add a
feature just to grow a list. Unfinished features must be labelled as such and must not be
presented as working.

## Documentation map

| Required topic | Canonical file in this repo |
|---|---|
| Project status | [CURRENT_STATUS.md](CURRENT_STATUS.md) |
| Build and run instructions | [BUILD_AND_RUN.md](BUILD_AND_RUN.md) |
| Architecture | [Documentation/TECHNICAL_DESIGN.md](Documentation/TECHNICAL_DESIGN.md), [Documentation/NETWORKING.md](Documentation/NETWORKING.md) |
| Decisions | `Documentation/DECISIONS/` (ADRs) |
| Roadmap | [Documentation/PRODUCTION_ROADMAP.md](Documentation/PRODUCTION_ROADMAP.md) |
| Known issues | [Documentation/KNOWN_ISSUES.md](Documentation/KNOWN_ISSUES.md) |
| Testing | [Documentation/TESTING.md](Documentation/TESTING.md) + `Documentation/AUDITS/` |
| Performance | [Documentation/PERFORMANCE.md](Documentation/PERFORMANCE.md) |
| Security | [Documentation/SECURITY.md](Documentation/SECURITY.md) |
| Operations / deployment | [Documentation/OPERATIONS.md](Documentation/OPERATIONS.md), [Documentation/DEPLOYMENT.md](Documentation/DEPLOYMENT.md) |
| Release checklist | [Documentation/RELEASE_CHECKLIST.md](Documentation/RELEASE_CHECKLIST.md) |
| Asset licences | [Documentation/ASSET_LICENCES.md](Documentation/ASSET_LICENCES.md) |
| Changelog / task registry | [CHANGELOG.md](CHANGELOG.md), [Documentation/TASK_REGISTRY.md](Documentation/TASK_REGISTRY.md) |
