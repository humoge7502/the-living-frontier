# KNOWN ISSUES

Open issues only, kept truthful. Resolved items move to the table at the bottom with the evidence
that closed them. Severity: Blocker = stops the phase · Major = degrades it · Minor = cosmetic.

| # | Issue | Severity | Status |
|---|---|---|---|
| KI-004 | Dev machine below Epic's recommended UE spec (24 GB RAM vs 32 GB). Editor runs reduced scalability; UBA link actions were killed at "Low on memory (48.0/50.5 GB)" and needed `-MaxParallelActions=2`. Large-map iteration is slow and full-quality photoreal work needs a better workstation or cloud GPU. | Major | Accepted mitigation |
| KI-005 | Free cloud GPU tiers are ephemeral/quota-limited — unsuitable for production servers | Major | Accepted (experiments only) |
| KI-006 | Working title "THE LIVING FRONTIER" — trademark/domain availability unverified | Minor | Check before release |
| KI-007 | **Dedicated-server target cannot be built.** The Launcher installed build has no Win64 `Server` platform in `[InstalledPlatforms]`; UBT fails at `UEBuildTarget.cs:1298` with *"Server targets are not currently supported from this engine distribution"*. `LivingFrontierServer.Target.cs` exists and is ready. Interim path is a listen server (`LivingFrontier.exe "LandingBasin?Listen"`), which is **not** equivalent. | Blocker (external) | Open — awaiting Epic's optional server-support download |
| KI-008 | ~~`ServerInteract` RPC round-trip unproven.~~ **Resolved 2026-12-26.** | Major | Resolved — see below |
| KI-009 | ~~**No persistence.**~~ **Resolved 2026-12-26** — inventory, scanner flag and position now save to Nakama/PostgreSQL and survive a restart. See Resolved table. | Blocker for Phase 3 | Resolved — see below |
| KI-010 | Cook emits `LogActor: Warning: SetReplicates called on non-initialized actor Default__LFResourceNode` (and `Default__LFWorkbench`). Cosmetic — the constructor sets the flag on the CDO before the actor exists. Intended fix is assigning `bReplicates = true` directly. | Minor | Open |
| KI-011 | No real character or creature art; the player is an engine Cube primitive and creatures are basic shapes. Phase 1 blockout only. | Major (visual) | Open — P3 art work |
| KI-012 | Unreal MCP editor plugin absent in this 5.7.4 install; editor automation is CLI/Python only | Minor | Open — revisit on an engine that ships it |
| KI-018 | Dev account bridge derives the Nakama account from the player name (`ULFPersistenceComponent::MakeAccountEmail`), so two players sharing a name share one save. Must be replaced by real account login before any shared deployment. | Major (dev-only) | Open by design until account UI exists |
| KI-019 | Nakama 3.24.0 HTTP `POST /v2/rpc/{id}` answers `RPC ID must be set` for every id, including valid ones and the documented `?unwrap` form. RPCs therefore go over the realtime WebSocket instead. Not investigated further because the socket path works and is the correct game-client transport. | Minor | Accepted |
| KI-020 | Persistence covers inventory, scanner flag and position only; currency and progression are written as constants and settlements are not persisted at all. | Major | Open — P6 progression work |

## Resolved

| # | Issue | Closed by |
|---|---|---|
| KI-001 | Unreal Engine 5 not installed | UE 5.7.4 installed 2026-12-24; UBT builds exit 0 |
| KI-002 | Visual Studio 2022 C++ workload missing | VS 2022 Community installed; cl 19.44 + SDK 26100 verified via vswhere |
| KI-003 | Blender not installed | Blender 5.3.1 installed; `--version` verified |
| KI-013 | Clients spawned a duplicate unowned copy of the basin and creatures | `ALFBlockoutGenerator::BeginPlay` returns without authority; verified 1 spawn on server, 0 on each client (2026-12-25) |
| KI-014 | UHT rejected a replicated `TMap` inventory (*"Replicated maps are not supported"*) | Inventory converted to `TArray<FLFInventoryEntry>` + `USTRUCT` (2026-12-25) |
| KI-015 | Cooker missed materials loaded via runtime `LoadObject` string paths | `DirectoriesToAlwaysCook` for `/Game/Materials` and `/Game/Maps` in `DefaultGame.ini`; verified all 7 materials cooked |
| KI-008 | `ServerInteract` RPC round-trip unproven — no client had driven the wire path | **Proven with a two-client harness (2026-12-26).** Server log shows the full chain: client fired `Interact()` → `LF ServerInteract: pawn ... resolved target 'LFResourceNode_2147482105'` → `authoritative harvest recorded (2)`. All six gates pass in `Tools/build-tools/multiplayer_harness.ps1`. Fixes required: the probe now waits indefinitely for a late-joining client instead of failing permanently after a fixed window; it re-aims the probe pawn every tick (a single aim went stale as the pawn fell); and `TraceInteractTarget()` no longer uses the camera boom for non-locally-controlled pawns on the server |
| KI-017 | **Interact range was unreachable — the core loop was blocked.** `TraceInteractTarget()` started the trace at the third-person camera, which sits 450cm behind the pawn, so a 350cm base range ended ~100cm *behind* the player. Nothing in front was ever hit, yet the server self-check "passed" because it calls `TryInteractWith()` directly and never runs the trace. Players could not harvest the Ferrite needed to craft the Survey Scanner that extends range to 650cm — a deadlock. | Blocker (was) | Fixed 2026-12-26: trace now starts at the pawn's eye point, using the camera only for aim (and only for locally controlled pawns). Unreachable-range regression is exactly what KI-008's probe now guards |
| KI-016 | The RPC probe gave up permanently after 90 attempts and was recorded as a failure even when clients joined later, reporting "RPC broken" when the probe had never run | Minor (test harness) | Fixed 2026-12-26: probe now waits for a remote pawn indefinitely and only a fired probe decides pass/fail |
| KI-009 | **No persistence** — inventory lived in server memory for the life of the process, so a restart lost everything | Blocker (was) | **Closed 2026-12-26 with live evidence.** Backend RPCs (`lf_save_character`/`lf_load_character`) with idempotency-key replay and sequence rollback guards; `Tests/Integration/nakama_persistence_smoke.mjs` 14/14 including six hostile payloads and `RESTART_SURVIVAL: PASS`; and in-game: save seq 1 → `docker restart` → `Restored ... seq 1` → save seq 2, with DB row `[{FerriteShard, count 2}]` and `lf_audit_log` entries. Three defects were found only by running it: INI strips everything after `//` (URL arrived as `http:`), a host guard that misreported the cause, and a port test that treated the scheme's `:` as a separator and sent requests to port 80 |
