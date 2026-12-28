# HANDOFF â€” THE LIVING FRONTIER

Snapshot written 2026-12-27 (session with limited remaining context).

## Repository state

- Branch: `feat/phase0-foundation`. Remote `origin` = github.com/humoge7502/the-living-frontier.
- HEAD (at handoff): `3462d1f` (then `2d62bb2` spawn clamp; later commits by both agents - check `git log`)
- Working tree: clean except untracked audit reports left by a concurrent agent
  (`Documentation/AUDITS/2026-12-27-buildcheck-diag-2client*.md`, `...trade-e2e-2client.md`,
  `...trade-ui-regression-2client.md`). Do not delete them.
- **A second agent commits in this same working tree.** Its commits interleave with ours
  (trade UI/probes, chat, demolition, diagnostics). Re-check `git status` / `git log` before editing;
  the shared hot files are `LFAutoTestReporter.*`, `LivingFrontierCharacter.*`, `Tools/build-tools/multiplayer_harness.ps1`.

## Build / test baseline (all re-verified this session)

- `LivingFrontierEditor Win64 Development` â†’ Result: Succeeded.
- `LivingFrontier Win64 Development` â†’ Result: Succeeded.
- Multiplayer harness (2 clients, 70 s): **13/13 gates PASS**, verdict "all checks passed"
  (`Documentation/AUDITS/2026-12-27-damage-flash.md`). Gates now cover join, net driver, replication,
  authority, write refusals, Interact RPC probe, Demolish RPC probe, in-game trade, trade request/
  accept/cancel wire probes, chat wire probe, chat validation refusals.
- `Tools/build-tools/world_restart_test.ps1` PASS: structures persist across a server restart
  (last: saved 29 â†’ restored 29, seq 1135).
- Backend suites: persistence 21/21, economy 18/18, trade 43/43, nakama_world_smoke 17/17
  (WORLD_RESTART_SURVIVAL PASS).
- Known flaky: demolish wire probe failed twice then passed on the same binaries â€” `KI-027`.

## Verified working (evidence-backed this session)

- **Structure persistence** â€” `ALFSettlementRegistry::LoadWorld/SaveWorld/RequestWorldSave`; save-log
  now reports the true written count; a save requested while one is in flight is re-armed instead of
  dropped. Owner-only demolition (X) with self-check 2/0; demolished structure stays gone after restart.
- **Discovery loop** â€” scan (F), site state amberâ†’cyan, archive (J) with title+lore, toast + chime on
  journal growth, scan miss / already-charted messages, beacon breathing + 1.6 s charted pulse,
  HUD compass (heading, nearest charted, unnamed nearest uncharted signal), 7 authored sites.
- **Onboarding / HUD** â€” OBJECTIVES checklist, full controls hint, stamina line + flash on damage,
  health flash on damage.
- **Stamina** â€” replicated 0â€“100, drain 15/s while sprinting+moving, regen 10/s; server-authoritative.
- **Audio** â€” `Art/Source/generate_audio.py` (stdlib synth) â†’ `import_audio.py` â†’ `/Game/Audio`
  (scan ping, discovery chime, denied, harvest tick, build thud, 12 s ambience), cooked via
  `DirectoriesToAlwaysCook`; hooks: scan ping, denied, chime, ambience, harvest tick. Not audible-verified
  (harness runs `-nosound`).
- **Performance** â€” frame-time instrumentation in `ALFAutoTestReporter` (per-10 s window, over-33/16 ms
  counters) recorded in `Documentation/PERFORMANCE.md`; server steady-state avg 3.0â€“5.2 ms, p95 5.5â€“10.6 ms,
  zero frames >33 ms; hitches only in the startup/self-check windows. Simulation only (-nullrhi), no GPU numbers.

## Known issues worth knowing

- `KI-007` dedicated-server target cannot be built (Launcher engine lacks Win64 Server) â€” external blocker.
- `KI-011` blockout art quality (meshes now exist; quality/animations still early).
- `KI-024` players were spawning far above the basin; server recovery exists; **root cause still open** â€”
  no `PlayerStart` exists anywhere in source, so the map's start actor is the suspect. Investigation not started.
- `KI-025` trading: backend + in-game panel + wire probes exist; no market/admin tooling.
- `KI-027` demolish wire probe intermittent.
- Assistance: `Documentation/KNOWN_ISSUES.md`, `Documentation/TASK_REGISTRY.md`,
  `CURRENT_STATUS.md` (2026-12-27 snapshot appended), `CHANGELOG.md`.

## Next steps

1. Investigate `KI-024` (high spawn) â€” look at the map's PlayerStart / `LandingBasin.umap`.
2. Real GPU/Insights frame-time measurement (currently only headless simulation numbers).
3. Art pass: import/Blender-quality meshes, materials, animation.
4. Demolish probe flake (`KI-027`): add logging to `ServerDemolish` receive/refusal path.
5. Dedicated-server: still blocked by launcher engine (KI-007).

## Useful commands

- Build: `cmd /c '"C:\Users\shubh\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" LivingFrontier Win64 Development -Project="C:\Users\shubh\game\Game\LivingFrontier.uproject" -WaitMutex -NoHotReload'`
- Harness: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 70 -ReportPath "...md"`
- Restart test: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\world_restart_test.ps1`
- Cook: `UnrealEditor-Cmd.exe <uproject> -run=Cook -TargetPlatform=Windows -unattended -nullrhi` (86 s; output
  `Game/Saved/Cooked/Windows/LivingFrontier/Content/...`).
- DB: `docker compose exec -T postgres psql -U livingfrontier -d nakama -c "..."`.

## Late 2026-12-27 update (after the snapshot above)

- KI-024 **root cause found and fixed**: the imported art meshes (SM_AlienTree/SM_Rock/...) had
  100x oversized auto-generated convex collision (FBX unit factor). Every tree/rock was an invisible
  giant collider; joining clients' spawn capsule was "encroached" at (0,0,250) and the engine's
  FindTeleportSpot pushed the pawn to Z~96,921. Fixed by rebuilding collision as simple boxes at
  true render bounds (`Art/Source/fix_collision.py`, also run by `import_assets.py`), assets recooked.
  Evidence: `Documentation/AUDITS/2026-12-27-ki-024-collision-root-cause.md`.
- Follow-ons fixed in the same change: world document dedupe by structure id (the self-check probe
  structure had accumulated 59 duplicate copies at the spawn); ChoosePlayerStart fallback to a
  transient TargetPoint at the nearest free spot when the engine returns no start; persisted
  position guard (bounds+finite) on load/save; new characters save immediately after load (fixes
  trade `character_not_found` for freshly joined clients).
- Verified after these fixes: 2-client harness 70 s **13/13 PASS twice**
  (`2026-12-27-spawn-fallback2-70s.md`, `2026-12-27-spawn-fallback3-70s.md`); Editor + Game build green.
- Note: the other agent is active in the same tree (uncommitted edits to LFAutoTestReporter.*,
  multiplayer_harness.ps1 at the time of writing; commits ef60c4b/b517886 about sprint replication KI-029).
- Still open: KI-007 dedicated server (external), KI-011 art quality, T-032 audio unverified by ear,
  no GPU/Insights measurement, no human input/visual pass.

## Latest update (2026-12-27 late / 2026-12-28)

- **Harness baseline is 16/16 gates** (2 clients, 100 s): the earlier set plus the remote-client
  sprint probe (ServerSetSprinting) and two settings-panel probes (Escape open/close; quality
  preset applied to UGameUserSettings).
- **Chat** (T-038 verified): `ALFChatRelay` server-authoritative; 13/13 run at the time. Limits in KI-028.
- **Trade wire**: ServerRequestTrade / ServerAcceptTrade / ServerCancelTrade each fired from a remote
  client and judged by the broker.
- **T-022 verified**: editor verifier passes for all 7 SM_* meshes; cooked build contains them; a
  cooked run shows zero creature fallback warnings and `LF BodyMesh -> SM_Explorer` for the player.
- **KI-029 fixed**: `ServerSetSprinting` RPC added so a remote client's sprint reaches the server;
  remote-client probe passes. Drain/regen rates still not asserted.
- **KI-024 fixed by the other agent** (oversized auto-generated mesh collision; see its audit).
- **Settings & Controls panel** (T-039, verified): Escape opens/closes; controls list; Low/Medium/High
  presets via UGameUserSettings; Quit to desktop. An actual UButton click is not dispatched by the
  probe and the visual effect of a preset is unmeasured.
- **Still open**: KI-007 dedicated server (external), placeholder art quality, no GPU frame-time
  measurement, no main menu / character creation / character selection / account screen, KI-027
  intermittent demolish probe.

## Addendum (2026-12-28 â€” main menu + probes)

- **Harness baseline is 17/17 gates** (2 clients, 100 s): the 16 above plus the main-menu open/close
  probe. Reports: 2026-12-27-main-menu-probe-2client.md.
- **Main menu** (T-041, verified): ULFMainMenuWidget (all-C++ UMG), shown from
  ALFPlayerController::BeginPlay for normal sessions only (-lfautotest/-lfvisualqa skip it). The
  other agent extended it to Host / Join / Continue offline / Quit; a client-side probe opens and
  closes it via the controller API. Buttons are still not clicked through the UButton path.
- **Settings panel** (T-039, verified): Escape opens/closes; probe covers Escape round-trip and
  quality-preset application via UGameUserSettings. A UButton click scan is not dispatched.
- Still open: no character creation / character selection / account screen; production-quality art
  and animation; no GPU frame-time measurement; KI-007 dedicated server (launcher engine);
  KI-027 intermittent demolish probe; reconnection test script in progress by the other agent.
## Session addendum (2026-12-28, continuation â€” HEAD `9fae8ea`)

Snapshot after a long autonomous session; earlier sections above are still valid background.

### Commits landed this session (oldest first)

`7a16f78` creature ecology (movement fix, nearest-player, predator/prey, respawn) Â· `8da5856` KI-024 collision
hull rebuild (revealed 100x collision) Â· `b2d8fb7` packaging script Â· `943ed69` main-menu docs (main menu itself
by the other agent `024d210`) Â· `3b47382` stable local identity (KI-030) Â· `a715dfa` repackaged Â· `0ed9110`
real-renderer perf Â· `65883b4` Aether Bloom world event (T-045) Â· `9c9f304` EndPlay world-save flush (T-046) Â·
`fd5d523` backend load probe (T-047) Â· `294117c` world RPC access control (KI-032, T-048) Â· `80299b6` harness
verification of that guard Â· `9fae8ea` authorization probe (T-049).

### What is now true (evidence in Documentation/AUDITS/)

- **KI-024** (clients spawned at Z~96,900): root cause was 100x oversized auto-generated convex collision on the
  imported meshes; `Art/Source/fix_collision.py` rebuilds simple boxes, recooked. Clients spawn at Z=250.
  `Tools/probe_playerstart.py` proves PlayerStart is (0,0,250) yaw 35. `2026-12-27-ki-024-collision-root-cause.md`.
- **Stable identity (KI-030)**: `ULFLocalPlayer::GetNickname` returns a persisted `Pilot-<8 hex>` id from
  GameUserSettings; reconnect probe 8/8 (`2026-12-28-reconnect-after-identity-fix.md`). `-lfephemeralidentity`
  restores per-connection names for the multi-process harness.
- **World persistence**: settlements stored as own records + dedupe by id + pre-load save queue
  (`2026-12-27-settlement-persistence.md`); graceful-shutdown EndPlay flush (`2026-12-28-world-save-on-shutdown.md`)
  with `-lfquitafter=<s>` test hook; world doc seq ~1390-1400 in Postgres.
- **Creature ecology**: `bRunPhysicsWithNoController` (they never moved before), nearest-player targeting,
  predator hunts grazers (PreySenseRadius 6000), grazer flee, predation respawn 45 s;
  `LF Ecology:` log lines (`2026-12-27-creature-ecology-pass.md`).
- **Dynamic event**: `ALFWorldEventDirector` (Aether Bloom: x2 Ferrite yield for 45 s, first at 45 s, every 150 s,
  replicated flag, HUD line). `-lfeventdelay=<s>` test hook. Evidence 2026-12-28-world-event-aether-bloom.md.
- **Security**: world RPCs (`lf_save_world/lf_load_world`) restricted to the world-server account (KI-032);
  authorization probe 8/8 (`Tests/Security/nakama_authorization_probe.mjs`).
- **Performance**: real-renderer PERF windows (RTX 5050, 1280x720, one host, 70 s): avg 3.2-4.6 ms (220-310 fps),
  p95 4.1-5.8 ms, one >33 ms frame in window 1 only. PERF label now uses GUsingNullRHI. KI-031: intermittent
  `dxilconv.dll` PSO-precompile crash at real-renderer startup (seen once, next run fine).
- **QA tooling added**: `Tests/Performance/nakama_load_test.mjs` (100 users x 10 RPC = 1000/1000 ok, p50 9.8 ms,
  p95 71 ms); `Tests/Security/nakama_authorization_probe.mjs`; `Tools/build-tools/reconnect_test.ps1`;
  `Art/Source/fix_collision.py`; `Tools/probe_playerstart.py`, `probe_collision*.py`.
- **Packaged build**: `Dist/Windows` refreshed after the identity/menu/ecology commits (a715dfa) via
  `Tools/build-tools/package_windows.ps1`; headless self-test PASS, `-lfvisualqa` 5 PNGs exit 0; pixel stats
  unchanged from previous package. Dev config only - no installer, no clean-machine test.
- Harness baseline: 17-19 gates depending on the other agent's latest additions; my runs: 17/17 PASS (identity
  commit), 19 gates PASS (Aether Bloom), 17/17 PASS + 1 flake run (after world RPC guard).

### Still open (priority order suggestion)

1. KI-027-family **intermittent harvest/demolish RPC probe** (`LF ServerInteract ... resolved target 'none'`
   right after the probe teleports the client pawn to a node); run 1 after the ACL change failed there, run 2 passed.
2. KI-018 **account-backed identity / real login** (dev email bridge; world account password is a shared dev password).
3. Character creation / selection, account screen; menu buttons not clicked through the UButton path.
4. KI-011 / T-032: placeholder art quality, animations nonexistent, audio not audible-verified.
5. KI-007 dedicated server (launcher engine lacks Win64 Server) - external blocker.
6. KI-031 intermittent real-renderer PSO-precompile crash in dxilconv.dll.
7. No CI job runs the backend integration suites (ci.yml only does compose/secret checks; Unreal build job is if: false).
8. World-event schedule not persisted; HUD text not visually inspected; only one event type.

### Working notes for the next session

- A second agent commits in the same tree: re-check `git status`/`git log` before any edit; stage only your own
  files/hunks. It is often running a harness (LivingFrontier.exe locks the link) - wait for 0 processes before Build.bat.
- `-lfautotest` clients: the harness passes `-lfephemeralidentity` (added this session) - keep it in both server and client args.
- Build: `cmd /c '"C:\Users\shubh\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" LivingFrontier Win64 Development -Project="C:\Users\shubh\game\Game\LivingFrontier.uproject" -WaitMutex -NoHotReload'`
- Harness: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -ReportPath "...md"`
- After changing backend JS: `docker compose restart nakama` then wait for healthy; syntax check `node --check Backend/nakama/index.js`.
- World document backup/restore via Postgres value::text (see `.git/world_backup_before_test.json` and `.git/restore_world2.mjs` pattern: authenticate as world_main, seq=current+1).
- Run reconnect probe: `powershell -File Tools\build-tools\reconnect_test.ps1 -ReportPath ...`.
