# CURRENT STATUS — THE LIVING FRONTIER

Last updated: 2026-12-26 (player persistence verified end-to-end: save -> restart -> reload).
Single living source of truth. No manufactured progress: unverified claims are marked as such.

## Persistence (verified 2026-12-26)

Player state now survives a server restart and a backend restart, proven in the running game
(not only in a test harness):

```
run 1:  Nakama realtime socket connected
        Persistence ready for char_Krishna-81EB8CE19089 (new character)
        Save OK: saved seq 1 (applied=yes duplicate=no)
[docker restart livingfrontier-nakama-1]
run 2:  Restored char_Krishna-81EB8CE19089: 1 stack(s), scanner=no, seq 1
        Save OK: saved seq 2
DB:     lf_character value = [{id: FerriteShard, count: 2}]; lf_audit_log rows present
```

- Backend: `Backend/nakama/index.js` RPCs `lf_save_character` / `lf_load_character` / `lf_health`.
  Idempotency-key replay guard, monotonic-sequence rollback guard, compare-and-swap writes,
  bounded payload validation, audit log (`002_character_persistence.sql`).
- Integration suite `Tests/Integration/nakama_persistence_smoke.mjs`: **14/14 pass**, including six
  hostile-payload rejections and a `RESTART_SURVIVAL: PASS` check.
- Client: `ULFNakamaClient` (HTTP auth + realtime-socket RPC) and `ULFPersistenceComponent`
  (server-only, debounced saves, fresh idempotency key + increasing sequence per write).
- Unreal automation tests `LivingFrontier.Networking.*`: **3/3 pass**.

Known limits of this: the dev account bridge derives an account from the player name, so two
players sharing a name share a save (KI-018); settlements/buildings are not persisted; and
the HTTP `/v2/rpc/{id}` gateway rejects every id in the pinned 3.24.0 build, so RPCs must go
over the realtime socket (KI-019).

## Economy, progression and trading (verified 2026-12-26)

All four were proven end-to-end against the live stack (Nakama + PostgreSQL), not just compiled:

- **Currency** — `lf_transfer_credits` moves credits between two characters on ONE account as one
  versioned `storageWrite` batch (both balances + an idempotency ledger entry).
  `Tests/Integration/nakama_economy_smoke.mjs`: **18/18**. Replayed key is refused as a duplicate;
  over-budget, unknown-character, self-transfer, negative amount all rejected. Restart check:
  `before alice=300 bob=400 -> docker restart -> after 300/400`.
- **Credits are earned in play** — a resource node pays `CreditBountyPerHarvest` (5) through the
  same authority gate as the resource. Live: `Restored ... credits=0` -> harvest -> DB `credits 5`
  -> restart -> `Restored ... credits=10`.
- **Progression** — replicated Level/Xp, quadratic curve `100*(N-1)^2`, XP from harvesting (25)
  and crafting (120), HUD line, persisted. Live: xp 25 -> 50 -> 75 -> **level 2 at xp 100** -> 125;
  `Restored ... level=2 xp=100` after a restart.
- **Two-party trading escrow (credits + items)** — `lf_trade_offer` escrows the offerer's credits
  and item stacks at offer time; only the named counterparty may `lf_trade_accept` (one atomic
  batch: pay offerer, debit counterparty, release escrow); `lf_trade_cancel` refunds both.
  `Tests/Integration/nakama_trade_smoke.mjs`: **43/43** on three real accounts. Restart: pending
  escrow still accepted after `docker restart` -> `TRADE_RESTART_SURVIVAL: PASS`.

Limits: an expired offer needs the offerer to cancel to reclaim the escrow (no sweeper); the
trade RPCs have no in-game UI yet — they are backend-only.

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
  engine distribution"* — launcher UE 5.7.4 needs its optional server-support download (GUI option in Launcher).
  **Resolved to a working substitute, not to a dedicated server (2026-12-25):** a monolithic `Game` build has
  `WITH_SERVER_CODE=1` but `IsRunningDedicatedServer()` is false, so the `-server` switch creates no net driver.
  A cooked monolithic exe launched with the URL `"LandingBasin?Listen"` does create a `GameNetDriver` and bind a
  port, and that is what the Phase 2 evidence above was gathered on. The dedicated-server target is still blocked
  by the installed build; Server Target.cs stays for when support lands.
- **Unreal project compiles**: `LivingFrontier.uproject` (UE 5.7.4) + 8 modules (LFCore…LFUI) + Game/Editor Target.cs.
  Build (UBT, Win64 Development): **Result: Succeeded, exit 0** (2026-12-25). Headless editor smoke
  (`UnrealEditor-Cmd -run=CompileAllBlueprints -nullrhi`): **exit 0, 0 errors/warnings**.
- Claude-side integrations: `unreal-engine-skills-for-claude-code` plugin installed · Context7 MCP connected ·
  Playwright MCP registered in Claude Code (first-run health check timed out on npx download; warms up on next use).
- **Phase 2 authority + replication (2026-12-25)** — evidence in
  `Documentation/AUDITS/2026-12-25-phase2-authority-evidence.md`:
  - **A real server runs and clients join it.** Monolithic `LivingFrontier.exe "LandingBasin?Listen" -port=7777`
    → `IpNetDriver listening on port 7777`; two client processes → two `Join succeeded`.
  - **Server → client replication proven.** Replicated `ALFAutoTestReporter` counters arrive and advance on both
    clients (`replicated server tick 50, harvests 1 ... local net mode 3`), and no client increments them locally.
  - **Server-authoritative gameplay.** Server self-check through the shipped `TryInteractWith` gate:
    out-of-range harvest **rejected**, in-range harvest **accepted** (`inventory 0 -> 1`), 2 passed / 0 failed.
  - **Clients cannot write inventory.** Both clients attempted a direct `AddResource(..., 99)` and were refused
    (`client-side inventory write rejected (0 -> 0)`).
  - **Reconnect works.** Killing a client mid-session and rejoining produced a 3rd `Join succeeded`, and the new
    process received current world state (tick 121, harvests 1) rather than a reset.
  - Replicated gameplay actors: character (inventory `TArray<FLFInventoryEntry>`, scanner flag, `ServerInteract`
    RPC with server-side re-trace + range re-validation), `ALFResourceNode` charges, creatures with server-only AI;
    the blockout basin is now server-built only (fixed the client duplicate-spawn defect found 2026-12-25).

## What is incomplete
- Phase 1 vertical slice not built yet: no map/content/gameplay code beyond module skeletons (next work).
- **Unreal MCP editor-side plugin absent in this 5.7.4 install** (`ModelContextProtocol`/`AllToolsets` not present under
  Engine/Plugins — verified by search). Claude-side plugin is installed; engine MCP needs the plugin from a later
  engine version or Epic's drop-in — do NOT add phantom plugins to the .uproject. Fallback: editor GUI normally.
- CI (GitHub Actions), hooks enforcement, monitoring: designed, not yet implemented.
- Nakama client auth + dedicated-server prototype: Phase 2 (server runs; no client connected yet).
- **Phase 2 gaps that the evidence does not close** (all tracked in KNOWN_ISSUES):
  no dedicated-server build (launcher engine limitation); the `ServerInteract` RPC's network round-trip is
  unproven because headless clients send no input; no latency/packet-loss/bot-load testing; no persistence —
  inventory is in-memory for the life of the server process and is not written to Nakama/PostgreSQL.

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

## 2026-12-27 snapshot (later work; supersedes the "Next five tasks" list above)

Verified by run this date:
- **Structures persist across a server restart.** world_restart_test.ps1: baseline lf_world 1110|9 -> run 1
  "LF World: saved 10 structure(s)" -> process killed -> fresh process "restored 10 structure(s) from the
  world document (seq 1111)" PASS. Later runs reached 29 structures restored. Backend suite nakama_world_smoke 17/17
  (WORLD_RESTART_SURVIVAL PASS). Save-path fix: a save requested while another was in flight was dropped.
- **Discoveries persist** (lf_character discoveries list; restored on join).
- **Owner-only demolition (X)** plus a client-originated ServerDemolish probe; self-check 2 passed / 0 failed.
- **Discovery UX**: J archive panel (site title + lore), toast + discovery chime on journal growth, scan
  feedback ("nothing chartable in range" / "already charted"), beacon breathing + 1.6 s charted pulse,
  HUD compass (heading, nearest charted site bearing/distance, unnamed nearest uncharted signal),
  onboarding OBJECTIVES checklist and a complete controls hint (F/B/X/J/T).
- **Audio**: original synthesized set (Art/Source/generate_audio.py -> import_audio.py -> /Game/Audio):
  scan ping, discovery chime, denied tick, harvest tick, build thud, looping ambience. Cook verified to
  include them; audible playback not verified (harness runs -nosound).
- **Stamina** (server-authoritative, replicated 0..100; drains 15/s while sprinting, regens 10/s).
- **Performance measured** (simulation only, -nullrhi, 2 clients): server steady-state windows avg 3.0-5.2 ms,
  p95 5.5-10.6 ms, zero frames >33 ms; big hitches only in the first two windows (startup / self-checks).
  Client process ~0.51 ms avg. No GPU/rendering numbers, no Insights trace.
- **Harness**: 2-client run 7/7 gates PASS. Gates include client->server Interact RPC and ServerDemolish RPC;
  joins/authority/probe gates fall back to client heartbeat counters when the shared server log is deleted
  by a sibling test script. Earlier 10-client functional run 10/10 joined.

Still open: dedicated-server target (KI-007, launcher engine lacks Win64 Server), blockout art quality (KI-011),
no GPU frame-time measurement, no trade UI audit in docs beyond the in-game panel, no menu/main-menu flow.

## 2026-12-27 late snapshot — chat, trade wire proof, art meshes

Supersedes the harness count in the snapshot above.

- **Chat (T-038, verified).** `ALFChatRelay` is server-authoritative: it validates, normalises,
  rate-limits (one line per 0.35 s per player) and publishes every line, then replicates a bounded
  8-line transcript. It refuses empty/whitespace-only text and messages over 160 chars (the length
  check runs in `ServerSay_Validate` before any bandwidth is spent), and collapses newlines so a
  message cannot forge a second speaker's name. `ALivingFrontierCharacter::ServerSay` is the only
  entry point, so a line always carries the sender's own PlayerState name. Enter opens the chat
  panel, Escape closes it, and opening chat closes the trade panel first so they never compete
  for the input mode. Evidence: `Documentation/AUDITS/2026-12-27-chat-2client.md` — 13/13 gates
  PASS including the chat wire probe and the refusal self-check. Limits recorded as KI-028 (one
  global channel, no private messaging or moderation, transcript not persisted).
- **Trading proven over the wire.** `ServerRequestTrade`, `ServerAcceptTrade` and
  `ServerCancelTrade` are each fired from a real remote client in one run; the server judges each
  step from broker state. Evidence: `Documentation/AUDITS/2026-12-27-trade-accept-cancel-wire-2client.md`.
- **Imported art meshes (T-022, verified).** Editor verifier passes: all 7 `SM_*` meshes load as
  StaticMesh with real triangle counts. The cooked build contains all 7 plus 16 materials. A cooked
  run spawned 4 grazers + 1 predator with zero `could not load species mesh` warnings, and the
  player pawn logs `LF BodyMesh: 'BlockoutMesh' resolved to 'SM_Explorer'`. Evidence:
  `Documentation/AUDITS/2026-12-27-art-meshes-verified.md`. These are placeholder-quality meshes,
  not production art.
- **Harness baseline is now 16/16 gates** (2 clients, 100 s): the previous 7 plus trade
  request/accept/cancel wire probes, chat wire probe, chat validation refusals, the remote-client
  sprint probe (ServerSetSprinting raised the server pawn's MaxWalkSpeed) and the settings-panel
  Escape open/close probe.
- **Stamina (KI-029)** is fixed: ServerSetSprinting RPC added, remote-client probe passes; the
  drain/regen rates are still not asserted.
- **Settlements** persist as their own records (separate from the world document).
- **Settings & Controls panel** (Escape) added: controls list, Low/Medium/High graphics preset via
  UGameUserSettings, Quit to desktop.
- **Still open:** dedicated-server target (KI-007), KI-024 high spawns root cause (encroachment on an
  overlapping spawn point; fix pending), KI-027 intermittent demolish probe, no GPU frame-time
  measurement, placeholder-quality art, no main-menu / character-creation / account screen.
## 2026-12-28 — main menu, identity fix and 17/17 baseline

Supersedes the snapshots above.

- **Harness baseline is 17/17 gates** (2 clients, 100 s): the 16 above plus the main-menu open/close
  probe. Evidence: `Documentation/AUDITS/2026-12-27-main-menu-probe-2client.md`.
- **Main menu (T-041, verified open/close).** `ULFMainMenuWidget` (all-C++ UMG) is shown from
  `ALFPlayerController::BeginPlay` for normal sessions only (`-lfautotest`/`-lfvisualqa` skip it);
  it offers Host world (listen server), Join local server (127.0.0.1:7777), Continue offline,
  Settings and Quit. The probe opens and closes it via the controller API — buttons are not clicked
  through the UButton path and travels are unexercised.
- **Settings & Controls (T-039, verified).** Escape opens/closes; Low/Medium/High presets via
  `UGameUserSettings::SetOverallScalabilityLevel` + `ApplySettings(false)` + `SaveSettings()`;
  Quit to desktop. Not measured: the visual/frame-time effect of a preset.
- **KI-024 fixed** by the other agent: imported meshes' auto collision was 100x oversized and
  caused the extreme spawn encroachment; collision regenerated at true scale, with dedupe and
  position guards. (Supersedes "fix pending" above.)
- **Reconnect + stable identity (KI-030 / T-042).** A new connection/kill-rejoin used to get a new
  engine-generated name and therefore a new character. A per-installation `Pilot-<8 hex>` id
  (`ULFLocalPlayer::GetNickname`, stored in GameUserSettings.ini; `-lfephemeralidentity` keeps test
  processes distinct) now makes reconnect restore the same character. Verified: reconnect probe
  8/8 PASS (same identity before/after; `loaded seq 7`) and 2-client harness 17/17 PASS with the
  flag. Dev-grade only: not authenticated, one identity per installation/profile.
  Evidence: `2026-12-28-identity-fix.md`, `2026-12-28-reconnect-after-identity-fix.md`,
  `2026-12-28-identity-harness-2client.md`.
- **Still open:** dedicated-server target (KI-007, launcher engine lacks Win64 Server); KI-018
  account-backed identity/authentication; character creation/selection; menu/settings buttons not
  input-tested; KI-027 intermittent demolish probe; no GPU frame-time measurement; placeholder-quality
  art/animation; no production audio.
## 2026-12-28 - inventory & field-record panel (T-043)

- **Inventory panel added (T-043).** `ULFInventoryWidget` (all-C++ UMG) lists the replicated inventory
  stacks, credits, level/XP and Survey Scanner state; opened with I (bound directly via
  `BindKey(EKeys::I)`), closed with I or Escape; opening chat or the inventory closes the other
  open panels (trade/settings). The server stays authoritative - the panel is a reader.
- **Harness baseline is now 18/18 gates** (2 clients, 100 s): the 17 above plus "Inventory panel
  open/close" (probe passed on both clients). Evidence: `Documentation/AUDITS/2026-12-28-inventory-panel-2client.md`.
- Not asserted: I-key dispatch (the probe uses the controller API), the rendered text content, or a screenshot.

## 2026-12-28 - survey map panel (T-044)

- **Survey map added (T-044).** `ULFMapWidget` (all-C++ UMG) draws the basin plan with a numbered
  marker for each charted discovery site, a YOU marker, and a distance legend; opened with M
  (`BindKey(EKeys::M)`), closed with M or Escape. Only sites in the character's replicated journal
  are shown; the map is a reader.
- **Harness baseline is now 19/19 gates** (2 clients, 100 s): the 18 above plus "Map panel
  open/close" (probe passed on both clients). Evidence: `Documentation/AUDITS/2026-12-28-map-panel-2client.md`.
- Not asserted: M-key dispatch (probe uses the controller API), rendered pixels/screenshots, or
  marker positions.
## 2026-12-28 - wire probes settle on observation (KI-027 reliability)

- The harvest and demolish RPC probes no longer wait for their deadline timers to log a verdict:
  `CheckRpcProbeHarvest` / `CheckDemolishProbeRemoval` poll every server tick and settle the moment
  the harvest/structure change is observed. Failure deadlines raised to 30 s (was 12 s / 14 s).
  This removes the test-timeout failure mode seen under a concurrent cook (KI-027); the probe
  logic changed, no game code. Verified 19/19 gates; PASS logged 1.6 s after arming.
  Evidence: `Documentation/AUDITS/2026-12-28-demolish-probe-reliability.md`.
## 2026-12-28 - key-dispatch probes + trade-check save wait

- The inventory (I) and map (M) probes now dispatch simulated key taps via
  `APlayerController::InputKey(FInputKeyEventArgs::CreateSimulated(...))`, so they exercise the
  real input path (`BindKey -> Toggle`). InputKey is processed on the next input tick, so the probe
  checks one stage later. Both gates PASS on both clients (`2026-12-28-input-key-dispatch-4.md`).
- `ArmTradeSelfCheck` now waits for both characters to have `GetLastStoredSequence() >= 1`
  (retry 1 s up to 20 times). Without it the early-settling demolish probe (KI-027) started the
  trade check before a new client's first debounced save, and the backend answered
  `character_not_found`.
- Clean 2-client harness 100 s: 19/19 gates PASS. Known open: harvest RPC probe can still
  intermittently fail with `resolved target 'none'` (KI-033, test harness only).
## 2026-12-28 - KI-033 fixed (depleted-node probe target); trade check uses explicit partner

- The harvest probe's sight test accepted "no hit = clear path", which matched a depleted resource
  node (hidden, collision disabled until respawn): the probe then aimed at empty air and every
  ServerInteract resolved `none`. `ArmRpcProbe` now skips `ALFResourceNode::IsDepleted()` nodes.
- The trade-check broker could pick the wrong counterparty when a freshly joined client's own
  movement replication reverted the probe's teleport of the other client. `HandleOfferRequest`
  takes an optional `ExplicitPartner` (harness only) and `ArmTradeSelfCheck` passes its partner.
- Verified: clean 2-client harness 100 s -> 19/19 gates PASS
  (`2026-12-28-ki033-depleted-node-probe-3.md`). KI-033 is Resolved in KNOWN_ISSUES.
## 2026-12-28 - crafting panel (T-050)

- **Crafting panel added (C).** `ULFCraftingWidget` (all-C++ UMG) shows the Survey Scanner recipe
  (3 x Ferrite Shard), affordability/owned status and a Craft button that calls
  `ALivingFrontierCharacter::RequestCraftScanner()`; the server finds the nearest workbench within
  reach and runs the production `ALFWorkbench::TryCraftScanner` transaction.
- **Harness baseline is now 20/20 gates** (2 clients, 100 s): the 19 above plus "Crafting panel
  open/close", the probe dispatching a simulated C key through `InputKey -> BindKey`.
  Evidence: `Documentation/AUDITS/2026-12-28-crafting-panel-2client.md`.
- Not asserted: the Craft button click path (no client-originated craft success log) or a screenshot.
## 2026-12-28 - level-up reward: max health grows with level (T-051)

- `GetMaxHealth()` is now 100 + 10 per level above 1 (the old flat `MaxHealth = 100` constant is
  `BaseMaxHealth` + `HealthPerLevel`); respawn restores to that; the level-up message shows it.
- New authority self-check 9 passes in the 2-client harness: `level 21 -> 22 raised max health
  300 -> 310` (8 passed, 0 failed). All 20 gates PASS.
  Evidence: `Documentation/AUDITS/2026-12-28-level-health-reward.md`.
- Not asserted: healing on level-up, or a screenshot of the HUD health line.
## 2026-12-28 - out-of-combat health regeneration (T-053)

- `TakeDamage` resets `TimeSinceDamage`; the server Tick regenerates 4 health/s after 8 s without
  damage, capped at the level-scaled `GetMaxHealth()` and only while alive (server-authoritative).
- Deferred authority check 10 passes: `health 290 -> 314 (max 320)` after 14 s; authority checks
  now 9 passed / 0 failed; all 20 harness gates PASS.
  Evidence: `Documentation/AUDITS/2026-12-28-health-regen.md`.
- Not asserted: that no health is restored before the 8 s delay, or the client HUD value.
## 2026-12-28 - social / players panel (T-055)

- `ULFSocialWidget` (all-C++ UMG, key O): lists connected players from the replicated player list
  with name, level and distance (local player marked "you"). Friends/parties/guilds remain unimplemented.
- Harness baseline is now 21/21 gates (2 clients, 100 s): the 20 above plus "Social panel open/close"
  via a simulated O key through InputKey -> BindKey. Evidence:
  `Documentation/AUDITS/2026-12-28-social-panel-2client.md`.
- Not asserted: the rendered roster text or screenshots.
## 2026-12-28 - character / equipment sheet (T-057)

- `ULFCharacterSheetWidget` (all-C++ UMG, key K) shows the replicated character sheet: pilot,
  health/max, stamina, level + XP to next, credits, structures built, sites charted and the equipped
  Survey Scanner with its 6.5 m reach.
- Harness baseline is now 22/22 gates (2 clients, 100 s): the 21 above plus "Character sheet
  open/close" via a simulated K key. Evidence:
  `Documentation/AUDITS/2026-12-28-character-sheet-2client.md`.
- Not asserted: the rendered sheet text or screenshots.
## 2026-12-28 - settlement & structures overview panel (T-059)

- `ULFSettlementWidget` (all-C++ UMG, key N): count/owner summary + sorted list of the replicated
  `ALFStructure` actors (id, owner, distance, "yours"). Reader only; settlement rules stay server-side.
- Harness baseline is now 23/23 gates (2 clients, 100 s): the 22 above plus "Settlement panel
  open/close" via a simulated N key. Evidence:
  `Documentation/AUDITS/2026-12-28-settlement-panel-2client-r2.md`.
- The accept/cancel trade wire probes now pass their armed client explicitly to
  `HandleOfferRequest` (nearest-player race exposed by the first run).
- Not asserted: the rendered text or screenshots.
## 2026-12-28 - accessibility: HUD size option (T-060)

- Settings gained an ACCESSIBILITY section with "HUD size: Normal" (1.0x) and "HUD size: Large"
  (1.3x); the value lives in GameUserSettings.ini `[LFAccessibility] HudScale` and is applied to the
  live HUD widget's render transform (applied directly on change; tick polling is a fallback).
- Harness baseline is now 24/24 gates (2 clients, 100 s): the 23 above plus "HUD scale
  accessibility" (probe reads render scale 1.30 applied then 1.00 restored on both clients).
  Evidence: `Documentation/AUDITS/2026-12-28-hud-scale-accessibility-r2.md`.
- Not asserted: the actual on-screen visual size (no screenshot).
## 2026-12-28 - dismantle refund (T-061)

- `TryDemolishTarget` refunds half the build cost (`CostAmount / 2` FerriteShard) to the owner when
  the production demolish gate succeeds; refused demolishes refund nothing.
- Demolish self-check G asserts the refund: `demolish check G pass ... (refund 4 ferrite)`,
  demolish self-check 3 passed / 0 failed. Harness 24/24 gates PASS, authority checks 9 / 0.
  Evidence: `Documentation/AUDITS/2026-12-28-dismantle-refund.md`.
## 2026-12-28 - level-up heal + regen-check isolation (T-062)

- `AwardXp` heals 10 health per level gained (capped at the new max) and the level-up message shows
  both; authority check 9 asserts the heal.
- `TakeDamage` honours `CanBeDamaged`; check 10 now disables damage on its pawn for the regen
  window (a predator hit had reset the 8 s delay in r1 and failed it).
- 24/24 harness gates PASS, authority checks 9 passed / 0 failed. Evidence:
  `Documentation/AUDITS/2026-12-28-levelup-heal-r2.md`.
## 2026-12-28 - two more discovery sites (T-064)

- Added `Site_Glass_Tide` and `Site_Quiet_Monolith` to the landing-basin discovery sites (authored
  lore, stable ids); the generator logs `9 discovery sites`, the discovery self-check passes 3/0
  using the new site (journal 9).
- `ArmTradeWireProbe` now moves another ready player next to the armed client when the trade
  check has teleported them away (fixes a "no ready counterparty" flake).
- 24/24 gates PASS. Evidence: `Documentation/AUDITS/2026-12-28-two-more-discovery-sites-r2.md`.
## 2026-12-28 - HUD milestone objectives (T-065)

- The HUD OBJECTIVES checklist now includes three longer-term milestones (chart 3 sites, build 3
  structures, reach level 5) derived from replicated state. 24/24 harness gates PASS.
  Evidence: `Documentation/AUDITS/2026-12-28-hud-milestone-objectives.md`.
## 2026-12-28 - second world event: Salvage Rush (T-067)

- `ALFWorldEventDirector` alternates Aether Bloom (ferrite yield x2) and Salvage Rush (harvest
  credits x2, replicated). `ALFResourceNode::Harvest` doubles the credit bounty during it; the HUD
  event line shows the Salvage Rush text. Hooks `-lfeventinterval` / `-lfeventstart`.
- Evidence: standalone runs logged the rotation and `Salvage Rush doubled the harvest credits ...
  to 10` (base 5); standard harness 24/24 gates PASS. Details:
  `Documentation/AUDITS/2026-12-28-salvage-rush.md`.
## 2026-12-28 - documentation hygiene (KNOWN_ISSUES / PRODUCTION_ROADMAP)

- KNOWN_ISSUES: fully resolved items moved out of the "Open" table into Resolved (15 open, 18
  resolved); partially resolved items stay open. PRODUCTION_ROADMAP's stale "nothing persists yet"
  status paragraph updated to the current implementation. Docs only.
## 2026-12-28 - map structure / player markers (T-070)

- The map plan now also shows green "S" markers for replicated structures and magenta "P" markers
  for other players, plus counts in the summary line. 25/25 harness gates PASS (includes the
  other agent's mission panel gate). Evidence:
  `Documentation/AUDITS/2026-12-28-map-structure-player-markers.md`.
## 2026-12-28 - authority check 11 (out-of-range build refused) (T-072)

- Self-check 11: TryBuildAt 6000 cm away returns null and spends nothing. Authority checks now
  10 passed / 0 failed; 25/25 harness gates PASS. A trade-check reload race seen in r1 is logged
  as KI-034 (intermittent, harness only; rerun passed). Evidence:
  `Documentation/AUDITS/2026-12-28-build-range-authority-check-r2.md`.
## 2026-12-28 - economy revision guard (T-074, KI-034 resolved)
- Diagnosed KI-034 as a real economic-integrity defect: trade/transfer RPCs mutated stored
  credits/inventory without advancing `seq`, so an autosave built from the pre-trade balance could
  overwrite the escrow (observed: offerer 1125 unchanged after paying 1, partner 5 -> 6).
- Character documents now carry `economyRevision` (backend + `FLFNakamaCharacterDoc`). The trade
  offer/accept/cancel RPCs and `lf_transfer_credits` bump it; `lf_save_character` refuses a save
  whose revision differs from the stored one with `economy_conflict`. The server echoes the
  revision in every save, reloads the stored document on `economy_conflict` before saving again,
  and reloads the offerer immediately after a successful offer.
- Verified: backend trade smoke 56/56 (13 new stale-save checks), full backend suite 6 suites /
  136 checks PASS, Win64 build, 2-client 100 s harness 25/25 gates PASS, authority 10/0. Evidence:
  `Documentation/AUDITS/2026-12-28-trade-economy-revision-guard.md`. KI-034 moved to Resolved.
## 2026-12-28 - world events announce themselves in chat (T-076)
- `ALFChatRelay::AnnounceSystem` adds a server-authored `FRONTIER` line to the replicated chat
  transcript. `ALFWorldEventDirector` announces Aether Bloom / Salvage Rush start and end, plus a
  restored persisted event ("... is underway - N s remaining").
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS including the new "World event
  chat announcement" gate; authority 10/0. Server log: `LF Chat: [SYSTEM] Salvage Rush is
  underway - 43 s remaining.` and `... has ended`. Evidence:
  `Documentation/AUDITS/2026-12-28-world-event-chat-announcements-r2.md`.
## 2026-12-28 - required production docs completed (T-078)
- Added the missing required documents: `ACCESSIBILITY.md`, `PLATFORM_SUPPORT.md`,
  `OPERATIONS.md`, `RELEASE_CHECKLIST.md`, `CHARACTER_BIBLE.md`, `CREATURE_BIBLE.md`.
  Content is code-verified and marks gaps truthfully (no remapping/controller/colour-blind
  presets; PC-only; no production deployment; dedicated server blocked by KI-007;
  release verdict: NOT RELEASE-READY). Docs only; no code changed.
## 2026-12-28 - Field Medkit: craftable healing consumable (T-081)
- New consumable: craft a Field Medkit at a workbench for 2 FerriteShard (max 5 carried, +60 XP); press H
  to heal 40 health (capped at max; nothing consumed at full health). Server-authoritative craft/use RPCs
  (no payload), persisted as a normal inventory stack. Crafting panel lists the recipe with a Craft Field
  Medkit button; inventory label "Field Medkit"; HUD controls line lists H medkit.
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority checks 11 passed / 0 failed
  (new authority check 12). Evidence: `Documentation/AUDITS/2026-12-28-field-medkit-r3.md`.
## 2026-12-28 - HUD shows the Field Medkit count (T-083)
- HUD resource line now reads `Ferrite Shard: N | Field Medkit: M (H use)` from the replicated
  inventory each tick. Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority 11/0.
  Not asserted: rendered pixels. Evidence: `Documentation/AUDITS/2026-12-28-hud-medkit-count.md`.
## 2026-12-28 - truthful docs refresh (T-084)
- ECONOMY_DESIGN recipes/XP updated for Field Medkit and level bonus; OPERATIONS harness baseline
  authority 11/0. Backend suites re-run: 6 suites / 136 checks PASS. Docs only.
## 2026-12-28 - 5-client regression attempt (T-085, not passed)
- Two 5-client runs (100 s, 120 s) on b2f0ca6: authority 11/0 and all server probes PASS (demolish
  PASS in r2), but the 5th client never finished engine startup inside the session window (tick 0),
  so the connected/replication/client-inventory gates fail at 4 of 5. Likely the 24 GB dev machine
  (KI-004; 3.5 GB free observed). 5-client scaling is NOT claimed for the current build. Reports:
  `Documentation/AUDITS/2026-12-28-five-client-regression-medkit(-r2).md`.
## 2026-12-28 - 5-client harness reliability + PASS (T-087)
- Harness now waits up to 180 s for every client to be "Welcomed by server" before the timed
  session; the client demolish probe keeps firing while the replicated probe flag is active
  (instead of stopping after 4 shots).
- Verified: 5-client 100 s harness -> 5/5 clients welcomed (13 s wait), ticks 166-169, authority
  checks 11 passed / 0 failed, 26/26 gates PASS including demolish. r1 (`...-five-client-join-wait.md`)
  joined 5/5 after 83 s but the demolish gate failed; r2 PASS. Evidence:
  `Documentation/AUDITS/2026-12-28-five-client-join-wait-r2.md`. Supersedes T-085's not-passed result.
## 2026-12-28 - 10-client 100 s scaling regression PASS (T-088)
- 10 of 10 clients joined after a 16 s startup wait; each saw 157-158 server ticks; authority
  checks 11 passed / 0 failed; 26/26 harness gates PASS. Evidence:
  `Documentation/AUDITS/2026-12-28-ten-client-scaling.md`. Listener-server scale on one 24 GB
  machine; no claim beyond 10 clients.
## 2026-12-28 - 15-client 100 s scaling regression PASS (T-089)
- 15 of 15 clients joined after a 57 s startup wait; each saw 336-341 server ticks; authority
  checks 11 passed / 0 failed; 26/26 harness gates PASS. Evidence:
  `Documentation/AUDITS/2026-12-28-fifteen-client-scaling.md`. Listen server on one 24 GB machine;
  no claim beyond 15 clients.
## 2026-12-28 - 25-client scaling attempt NOT reached (T-090)
- 25-client 100 s harness: 15 of 25 clients welcomed after the full 180 s startup wait; clients
  16-25 tick 0. All server-side checks passed (authority 11/0, wire probes, panels, event chat).
  Likely the 24 GB machine's memory limit (KI-004). 25-client scale NOT claimed. Evidence:
  `Documentation/AUDITS/2026-12-28-twentyfive-client-scaling.md`.
## 2026-12-28 - HUD world-event countdown (T-092)
- The world-event director now replicates its remaining-time clocks; the HUD event line shows
  `(N s left)` while Aether Bloom / Salvage Rush runs and `NEXT WORLD EVENT in N s` between events.
  Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority 11/0. Not asserted:
  rendered HUD pixels. Evidence: `Documentation/AUDITS/2026-12-28-world-event-countdown-hud.md`.
## 2026-12-28 - character sheet CONSUMABLES section (T-093)
- The K sheet now lists carried Field Medkits (`Field Medkit: N / 5 - press H to heal 40`), read
  from replicated inventory. Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS,
  authority 11/0. Not asserted: rendered pixels. Evidence:
  `Documentation/AUDITS/2026-12-28-character-sheet-consumables.md`.

## 2026-12-28 - second structure type: Aether Beacon (T-098)
- `ALFStructure` gains a replicated `ELFStructureType { Habitat, Beacon }`. Shift+B builds an **Aether Beacon** (1.5 x 1.5 x 8 m mast) for 5 Ferrite Shard and 120 XP; the habitat is unchanged (4 x 4 x 3 m, 8 Ferrite Shard, 200 XP). The affordability gate reads the per-type price (`GetCostForType`), the structure re-checks the same number when charging, and demolish refunds half the type's price.
- `TryBuildAtType` is the shared transaction; `BuildBeacon` + the no-payload `ServerBuildBeacon` RPC + `BuildBeacon` action (Shift+B); HUD controls line lists Shift+B beacon. The type round-trips through the existing world document with no schema change (beacon ids prefix `structb_`, habitat `struct_`; `RestoreOwnership` infers the type).
- Authority check 13 builds a beacon through the production path and asserts type / 5-Ferrite charge / structure counter / 2-Ferrite half refund; authority count is now **12 passed / 0 failed**.
- Fixed while verifying: `RestoreOwnership` set relative location on the root mesh (a live actor) and teleported restored structures and the demolish probe target to (0,0,150); the two corrupted world-document records were removed. `RestoreStructure` now pins the actor to `Record.Position` (also fixes a pre-existing +150 cm lift per restart). The demolish wire probe's client now aims at the replicated `DemolishProbeAimPoint`; `ServerDemolish` logs its resolved target and refusal reasons.
- Verified: Win64 build (exe 22:47:25); 2-client 100 s harness 26/26 gates PASS, authority 12/0, demolish probe PASS. Not asserted: rendered beacon visuals. Evidence: `Documentation/AUDITS/2026-12-28-aether-beacon-structure.md`.

## 2026-12-28 - Aether Beacon respawn anchor (T-099)
- The Aether Beacon now has a gameplay effect: on death a player respawns beside the nearest standing beacon they own (180 cm to the side of the mast, ground-traced height) instead of at the basin spawn; with no owned beacon the basin spawn stays the fallback. `ALivingFrontierCharacter::DieAndRespawn` selects the nearest complete `Beacon` structure owned by this character's stable id; no new replicated state. Respawn stays non-punitive (full health, no item loss).
- Authority check 14 builds a beacon, teleports the pawn to (5000,5000,400), kills it, asserts the respawn is within 500 cm of the beacon / >1000 cm from the death spot / full health, then demolishes the anchor and restores the wallet. Authority count: **13 passed / 0 failed**.
- Verified: Win64 build (exe 23:15:16); 2-client 100 s harness 26/26 gates PASS; server log `respawned at its Aether Beacon ... respawned 180 cm from the Aether Beacon`. Not asserted: on-screen respawn feedback. Evidence: `Documentation/AUDITS/2026-12-28-beacon-respawn-anchor.md`.

## 2026-12-28 - character sheet RESPAWN section (T-101)
- The K sheet now surfaces the anchor death uses: a RESPAWN section lists the standing Aether Beacons owned by this character (count and distance to the nearest) or states that the basin spawn applies and that Shift+B places a beacon. It reads the replicated `ALFStructure` state (`OwnerId`, `GetStructureType()`, `IsConstructionComplete()`); presentation only, the server still chooses the anchor in `DieAndRespawn`.
- Verified: Win64 build (exe 23:34:54); 2-client 100 s harness 26/26 gates PASS, authority 13/0, character sheet open/close probe PASS. Not asserted: rendered text pixels. Evidence: `Documentation/AUDITS/2026-12-28-character-sheet-respawn-anchor.md`.

## 2026-12-28 - authority check 15: persisted structure type inference (T-103)
- New authority check 15: two throwaway `ALFStructure` actors (spawned 5000 cm above the pawn) go through the production `RestoreOwnership` path with the ids the world document stores (`structb_123_456_789`, `struct_123_456_789`) and are asserted construction-complete with the right inferred `ELFStructureType`, matching per-type `CostAmount` (5 / 8) and owner name; both destroyed in the same frame and never registered. Authority count: **14 passed / 0 failed**.
- Verified: Win64 build (exe 23:47:30); 2-client 100 s harness 26/26 gates PASS; server log `authority check 15 pass - restored ids infer the right structure type (structb_ -> Beacon, cost 5; struct_ -> Habitat, cost 8).` Not asserted: a full save->restart reload of a beacon. Evidence: `Documentation/AUDITS/2026-12-28-authority-check-15-restore-type.md`.

## 2026-12-29 - Frontier Supply Terminal: the first currency sink (T-104)
- New replicated kiosk actor `ALFVendorTerminal` beside the basin workbench: Interact (E) buys one **Field Medkit for 30 credits** (cap 5 carried; `MedkitPrice`/`MaxMedkits`). `TryBuyMedkit` refuses at the cap or when `SpendCredits` fails with no mutation, then adds the Medkit; it runs through the existing server-only range-checked `TryInteractWith` path. HUD prompt `[E] Buy Field Medkit (30 credits, N/5 carried)`. First credits -> item direction in the economy.
- Authority check 16 teleports the pawn beside the terminal, funds the purchase if needed (stripping a medkit at cap), asserts `TryInteractWith(vendor)` true / credits -30 / Medkit +1, then undoes every change exactly. Authority count: **15 passed / 0 failed**.
- Verified: Win64 build (exe 00:21:33); 2-client 100 s harness **26/26 gates PASS** on the re-run. The first run was 20/26: the `Client->server trade RPC` wire probe and its chained gates failed with `insufficient_credits: balance 0 is below the offered 1` from a client character; the e2e trade, authority check 16 and everything else passed, and the immediate re-run on the same exe was 26/26. Root cause not determined - an intermittent trade-wire-probe failure. Not asserted: rendered vendor pixels / a real keypress. Evidence: `Documentation/AUDITS/2026-12-29-supply-terminal.md`.

## 2026-12-29 - known issue KI-035: intermittent trade-wire probe failure (T-105)
- Recorded the intermittent `Client->server trade RPC` wire-probe failure from T-104 run 1 (20/26; `insufficient_credits: balance 0` from a client character; chained gates skipped; e2e trade, authority 16 and panels passed; immediate re-run 26/26 on the same exe). Root cause undetermined - see `Documentation/KNOWN_ISSUES.md` KI-035. Docs only; no code change.

## 2026-12-29 - rebuild after the reverted trade-wire experiment, baseline restored (T-107)
- The exe on disk had been left as the experimental build (01:18:07, 23/26) after the KI-035 experiment was reverted. Win64 Development rebuilt from HEAD `89ee06d` (exe 01:29:10) and the 2-client 100 s harness re-run: **26/26 gates PASS**, authority **15 passed / 0 failed**, all trade-wire gates (request/accept/cancel), chat, sprint, demolish, e2e trade and panel probes PASS. No code change. Evidence: `Documentation/AUDITS/2026-12-29-rebuild-after-revert.md`.

## 2026-12-29 - HUD structure prompt: demolish hint / owner and type name (T-108)
- The HUD interact prompt now covers structures: aiming at your own shows `[X] Demolish <type>`, aiming at someone else's shows `<type> owned by <name>`, where `<type>` is `ALFStructure::GetTypeDisplayName()` (Aether Beacon / Habitat). The ownership test is the same `ULFPersistenceComponent::MakeCharacterId` id the server uses. Read-only; the server still validates demolish in `TryDemolishTarget`.
- Verified: Win64 build (exe 01:49:02; the shared tree also held the other agent's uncommitted settings WIP); 2-client 100 s harness 26/26 gates PASS, authority 15/0, demolish probe PASS. Not asserted: rendered prompt pixels, a real keypress. Evidence: `Documentation/AUDITS/2026-12-29-hud-structure-prompt.md`.

## 2026-12-29 - authority check 17: supply terminal carried-cap refusal (T-110)
- New authority check 17: the pawn is filled to `MaxMedkits` (5) and given at least 30 credits, then `TryInteractWith(vendor)` is called through the production gate and must return false with the credit balance and the Medkit count unchanged; carried medkits, wallet and position are restored exactly afterwards. Check 16 proves the purchase; this proves the cap refusal spends nothing. Authority count: **16 passed / 0 failed**.
- Verified: Win64 build (exe 02:03:54); 2-client 100 s harness 26/26 gates PASS; server log `authority check 17 pass - supply terminal refused the purchase at the carried cap with nothing spent (credits 1462, medkits 5).` Not asserted: the insufficient-credits refusal. Evidence: `Documentation/AUDITS/2026-12-29-authority-check-17-vendor-cap.md`.

## 2026-12-29 - map panel distinguishes Aether Beacons from habitats (T-112)
- The map panel now marks Aether Beacons as cyan `B` markers (habitats stay green `S`), counts beacons in the summary (`B beacons: %d`), and the header hint explains S / B / P. `ULFMapWidget::Refresh` reads the replicated `ALFStructure::GetStructureType()`; read-only presentation.
- Verified: Win64 build (exe 02:24:57); 2-client 100 s harness 26/26 gates PASS, authority 16/0, Map panel open/close probe PASS. Not asserted: rendered map pixels. Evidence: `Documentation/AUDITS/2026-12-29-map-beacon-markers.md`.

## 2026-12-29 - second currency sink: Ferrite cache kiosk (T-113)
- A second supply kiosk beside the medkit kiosk sells a Ferrite cache: Interact (E) buys **5 Ferrite Shard for 20 credits** (`ALFVendorTerminal::bSellsFerrite` replicated variant, `FerritePrice` 20, `FerriteAmount` 5, `TryBuyFerrite`, `TryBuy` dispatcher). The spawn is at (420, -180, 55) in `ALFBlockoutGenerator`; the HUD prompt shows the cache for that kiosk. Checks 16/17 select the medkit kiosk explicitly; new check 18 buys a cache and restores the state exactly.
- Verified: Win64 build (exe 02:51:22); 2-client 100 s harness 26/26 gates PASS, authority **17 passed / 0 failed**; `authority check 18 pass - Ferrite cache kiosk sold 5 Ferrite Shard for 20 credits (credits 20 -> 0, ferrite 0 -> 5)`. Not asserted: rendered pixels / real keypress. Evidence: `Documentation/AUDITS/2026-12-29-ferrite-cache-kiosk.md`.

## 2026-12-29 - HUD objectives: Aether Beacon line (T-115)
- The HUD objectives list gains an **Aether Beacon** line: `[ ] Build an Aether Beacon with [Shift+B] (5 Ferrite)` until this player owns a standing construction-complete `Beacon` (replicated `ALFStructure` actors, `GetOwnerId()` matched against the viewer's `MakeCharacterId`), then `[x]`. First objective line that teaches the beacon verb; read-only.
- Verified: Win64 build (exe 03:10:28); 2-client 100 s harness 26/26 gates PASS, authority 17/0, demolish probe PASS. Not asserted: rendered objective pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-beacon-objective.md`.

## 2026-12-29 - inventory panel lists your standing structures (T-116)
- The inventory panel (I) now shows `Your structures: %d habitat(s), %d Aether Beacon(s)` under the Survey Scanner line, counted from the replicated `ALFStructure` actors (construction-complete, `GetOwnerId()` = this character's `MakeCharacterId`, `GetStructureType()` splits beacon vs habitat). Read-only presentation.
- Verified: Win64 build (exe 07:08:23; the build was stalled by the environment for hours and later finished); 2-client 100 s harness 26/26 gates PASS, authority 17/0, Inventory panel probe PASS. Not asserted: rendered pixels. Evidence: `Documentation/AUDITS/2026-12-29-inventory-owned-structures.md`.

## 2026-12-29 - HUD own-beacon prompt names the respawn anchor (T-118)
- Aiming at an Aether Beacon you own now shows `[X] Demolish Aether Beacon (your respawn anchor)`; own habitats keep `[X] Demolish Habitat`, other structures `<type> owned by <name>`. Warns before dismantling the building `DieAndRespawn` uses. Read-only; `LFGameHUDWidget.cpp` only.
- Verified: Win64 build (exe 07:28:00; first link LNK1104 on a concurrent process, rebuild succeeded); 2-client 100 s harness 26/26 gates PASS, authority 17/0, demolish probe PASS. Not asserted: rendered prompt pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-beacon-anchor-prompt.md`.

## 2026-12-29 - HUD compass shows the distance to your nearest Aether Beacon (T-120)
- The HUD compass line gains `   |   respawn beacon N m` - the 2D distance to the nearest standing Aether Beacon this player owns (construction-complete, `GetOwnerId()` = viewer's `MakeCharacterId`), the anchor `DieAndRespawn` picks. Navigation aid back to the respawn point; read-only, `LFGameHUDWidget.cpp` only.
- Verified: Win64 build (exe 07:44:02; two link attempts LNK1104 against a concurrent build, retry succeeded); 2-client 100 s harness 26/26 gates PASS, authority 17/0, demolish probe PASS. Not asserted: rendered compass pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-compass-respawn-beacon.md`.

## 2026-12-29 - truthful docs sync after the beacon/vendor/HUD work (T-121)
- OPERATIONS and RELEASE_CHECKLIST no longer quote the stale authority 11/0 / checks 1-11 baseline: baseline is now 26/26 gates, authority 17/0, exe 07:44:02 (T-120); the checklist states the current 2-client run, the earlier 5/10/15-client passes and that 25-client is not reached (KI-004).
- Verification re-run: `node Tests/run_backend_suites.mjs` -> **6 suites passed, 0 failed**. Docs only.

## 2026-12-29 - 5-client scaling re-check on the current build (T-123)
- 5-client 100 s harness on the current exe (07:44:02, post-T-098 build): 5 of 5 clients welcomed after 2 s, 148 ticks each, **26/26 gates PASS**, authority **17 passed / 0 failed**; all probes PASS. First 5-client evidence on the current build (earlier passes were on older builds).
- `RELEASE_CHECKLIST.md` row 5 updated (current build: 2-client and 5-client runs 26/26, 17/0; 10/15-client passes on earlier builds; 25-client not reached, KI-004). Docs only. Evidence: `Documentation/AUDITS/2026-12-29-five-client-regression-post-beacon.md`.

## 2026-12-29 - 10-client scaling re-check on the current build (T-124)
- 10-client 100 s harness on the current exe (07:44:02, post-T-098 build): 10 of 10 clients welcomed after 19 s, 161-162 ticks each, **26/26 gates PASS**, authority **17 passed / 0 failed**; all probes PASS. First 10-client evidence on the current build (earlier pass was T-088 at authority 11/0).
- `RELEASE_CHECKLIST.md` row 5 updated (current build: 2-/5-/10-client runs 26/26, 17/0; 15-client pass on an earlier build, T-089; 25-client not reached, KI-004). Docs only. Evidence: `Documentation/AUDITS/2026-12-29-ten-client-regression-post-beacon.md`.

## 2026-12-29 - 15-client scaling re-check on the current build (T-125)
- 15-client 100 s harness on the current exe (07:44:02, post-T-098 build): 15 of 15 clients welcomed after 111 s, 311-312 ticks each, **26/26 gates PASS**, authority **17 passed / 0 failed**; all probes PASS. First 15-client evidence on the current build (earlier pass was T-089 at authority 11/0).
- `RELEASE_CHECKLIST.md` row 5 updated: current build has 2-, 5-, 10- and 15-client 100 s runs at 26/26, 17/0; 25-client not reached (KI-004). Docs only. Evidence: `Documentation/AUDITS/2026-12-29-fifteen-client-regression-post-beacon.md`.

## 2026-12-29 - 25-client scaling attempt on the current build: NOT reached (T-126)
- 25-client 100 s harness on the current exe (07:44:02): **15 of 25 clients welcomed after 181 s**; clients 16-25 stayed at tick 0, so connection/replication/client-write-refused gates fail. Every server-side check passed: authority 17/0, wire probes, chat, sprint, demolish, panels, world-event chat. Same as T-090 on the older build - the 24 GB machine cannot hold 25 client processes (KI-004). **25-client scale NOT claimed.**
- Current-build evidence: 2-, 5-, 10- and 15-client 100 s runs 26/26 gates, authority 17/0 (T-120, T-123, T-124, T-125). Docs only. Evidence: `Documentation/AUDITS/2026-12-29-twentyfive-client-post-beacon.md`.

## 2026-12-29 - crafting panel gains a supply-kiosk hint line (T-128)
- The crafting panel (C) now shows `Supply kiosks by the workbench: Field Medkit 30 credits, Ferrite cache 5 for 20 credits (Interact E).` under the Field Medkit recipe, pointing at the two `ALFVendorTerminal` kiosks (T-104, T-113). Static text; read-only; `LFCraftingWidget.cpp` only.
- Verified: Win64 build (exe 08:48:43; first link LNK1104 against a concurrent build, retry succeeded); 2-client 100 s harness 26/26 gates PASS, authority 17/0, Crafting panel probe PASS. Not asserted: rendered panel pixels. Evidence: `Documentation/AUDITS/2026-12-29-crafting-panel-vendor-hint.md`.

## 2026-12-29 - HUD compass shows the distance to the nearest supply kiosk (T-130)
- The HUD compass line gains `   |   supply kiosk N m` - the 2D distance to the nearest `ALFVendorTerminal` (medkit and Ferrite-cache kiosks by the workbench). Find-it hint for the currencies sinks; read-only, `LFGameHUDWidget.cpp` only.
- Verified: Win64 build (exe 09:01:25; first link LNK1104 against a concurrent build, retry succeeded); 2-client 100 s harness 26/26 gates PASS, authority 17/0, demolish probe PASS. Not asserted: rendered compass pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-compass-supply-kiosk.md`.

## 2026-12-29 - map panel marks the supply kiosks as amber V (T-131)
- The map now shows the two `ALFVendorTerminal` kiosks as amber `V` markers (after structures, beacons and players in the shared object-label pool) and the header explains `V = supply kiosk`. Complements the HUD compass `supply kiosk N m` fragment. Read-only, `LFMapWidget.cpp` only.
- Verified: Win64 build (exe 09:15:28; first link LNK1104 against a concurrent build, retry succeeded); 2-client 100 s harness 26/26 gates PASS, authority 17/0, map probe PASS. Not asserted: rendered map pixels. Evidence: `Documentation/AUDITS/2026-12-29-map-supply-kiosk-markers.md`.

## 2026-12-29 - known issue KI-037: discovery self-check skipped on repeat runs (T-133)
- Server log scan: `LFAutoTest SERVER: discovery self-check skipped - this character has already charted every site.` The persisted journal of the server character now holds all nine sites, so `RunDiscoverySelfCheck` returns early and discovery checks A/B/C are skipped on later runs (they pass on a fresh character). Recorded as KI-037 (Minor, test coverage gap) with fix direction; docs only.

## 2026-12-29 - KI-037 fallback: discovery self-check tries every connected pawn (T-134)
- `RunDiscoverySelfCheck` now loops over every connected pawn for an uncharted site and restores the pawn position afterwards, instead of using the first pawn only. Harness: 26/26 gates, authority 17/0 (exe 09:33:24). The log still shows the skip (`every connected character has already charted every site.`): the client journals also hold all nine sites on this dev data, so the check was not re-exercised; it should run on a fresh database. KI-037 remains open.

## 2026-12-29 - KI-037 fixed: discovery self-check waits for a client to join (T-137)
- Root cause: the 14 s discovery timer fired before the first client joined, when only the server pawn (full journal) existed. `RunDiscoverySelfCheck` now retries every 2 s up to 10 times while no connected pawn has an uncharted site (`DiscoverySkipRetries`). Verified: exe 09:47:40; 2-client harness 26/26 gates, authority 17/0; discovery checks A/B/C PASS on a freshly joined client (journal 0 -> 1, credits 0 -> 40), `discovery self-check complete - 3 passed, 0 failed`. KI-037 moved to Resolved in `KNOWN_ISSUES.md`. Evidence: `Documentation/AUDITS/2026-12-29-discovery-selfcheck-wait-for-client.md`.

## 2026-12-29 - backend suites re-run on the current tree (T-138)
- `node Tests/run_backend_suites.mjs` after the T-137 fix: **6 suites passed, 0 failed** (integration persistence, economy, trade, characters, missions; security authorization probe), EXIT=0. Docs only.

## 2026-12-29 - HUD journal line says (all charted) when every site is charted (T-139)
- The HUD journal line now reads `Sites charted: N / N (all charted)` once this character has charted every discovery site (the compass uncharted-signal hint is gone at that point). Read-only, `LFGameHUDWidget.cpp` only.
- Verified: Win64 build (exe 10:17:22); 2-client 100 s harness 26/26 gates PASS, authority 17/0. Not asserted: rendered HUD pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-journal-all-charted.md`.

## 2026-12-29 - character sheet shows the charted-sites denominator (T-140)
- The character sheet STATS line now shows `Sites charted: N / total` (like the HUD) when discovery sites exist; read-only, `LFCharacterSheetWidget.cpp` only.
- Verified: Win64 build (exe 10:27:29); 2-client 100 s harness 26/26 gates PASS, authority 17/0, character sheet probe PASS. Not asserted: rendered sheet pixels. Evidence: `Documentation/AUDITS/2026-12-29-character-sheet-sites-total.md`.
## 2026-12-29 - authority check 19: insufficient-credits refusal at the supply terminal (T-141)
- Added server authority check 19: with `MedkitPrice - 1` credits and carried medkits below the cap, `TryInteractWith` on the medkit kiosk must return false and change neither wallet nor inventory; medkits, wallet and position restored. Together with checks 16, 17 and 18 all three money-path outcomes (success, carried cap, insufficient funds) are covered. Test-only change, `LFAutoTestReporter.cpp` (+79).
- Verified: Win64 build (exe 10:40:23); 2-client 100 s harness **26/26 gates PASS**, authority **18 passed / 0 failed**; server log shows `authority check 19 pass ... (credits 29, medkits 1)`. `RELEASE_CHECKLIST.md` row 3/5 and `OPERATIONS.md` baseline refreshed to 18 checks / exe 10:40:23. Not asserted: concurrent purchase attempts. Evidence: `Documentation/AUDITS/2026-12-29-vendor-insufficient-credits-authority.md`.
## 2026-12-29 - authority check 20: non-owner demolish refused, structure stays standing, no refund (T-142)
- Added server authority check 20: a complete habitat owned by another character id (`struct_222_333_444`) is spawned 150 cm from the pawn; `TryDemolishTarget` must refuse, leave the actor valid and leave the carried refund resource unchanged. Probe actor destroyed afterwards. Test-only change, `LFAutoTestReporter.cpp` (+47, one hunk).
- Verified: Win64 build (exe 11:08:13); 2-client 100 s harness **26/26 gates PASS**, authority **19 passed / 0 failed**; log `authority check 20 pass ... no FerriteShard refund (carried 0)`; own-structure client demolish wire probe still PASS. `RELEASE_CHECKLIST.md` rows 3/5 and `OPERATIONS.md` baseline refreshed to 19 checks / exe 11:08:13. Not asserted: non-owner demolish via a real client RPC. Evidence: `Documentation/AUDITS/2026-12-29-non-owner-demolish-authority.md`.
## 2026-12-29 - discovery is per character; every player can chart a world site once (T-146)
- Fixed `ALFDiscoverySite::Discover`: a site already charted in the world (`bDiscovered`, presentation only) no longer refuses another character. The per-character journal still pays each character once; the first charter keeps the world visual/pulse. Added discovery self-check D for a second fresh character scanning the same already-known site.
- Verified on exe 12:02:44: Run A 2-client 100 s harness **26/26 gates PASS**, authority 19/0, trade accept/cancel PASS, D skipped by a join-timing race; Run B same exe **discovery self-check 4/0** (`check D pass ... journal 0 -> 1, credits 0 -> 40`), authority 19/0, but trade accept wire probe failed and 4 chained gates did not run (KI-035). Earlier 11:28:30 run also had discovery 4/0. Not asserted: D through client-originated ServerScan RPC. Commit 1e11211 message says T-143 before the ID was claimed; canonical task is T-146. Evidence: `Documentation/AUDITS/2026-12-29-per-character-discovery-final.md`.
## 2026-12-29 - discovery check D waits for a second fresh client; single run passes all gates and A-D (T-148)
- `RunDiscoverySelfCheck` now waits before checks A-C until a second connected character with an uncharted journal exists (2 s timer, up to 10 retries, new `DiscoverySecondWaitRetries`); with only one character it runs A-C after the wait and D skips. This closes the T-146 timing caveat where Run A passed 26/26 but skipped D and Run B had D pass but hit the intermittent trade-accept wire probe.
- Verified on exe 12:20:50 in one run: 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS, discovery self-check **A-D 4/0** (check D pass, journal 0 -> 1, credits 0 -> 40). Report: `Documentation/AUDITS/2026-12-29-discovery-check-d-wait.md`.
## 2026-12-29 - HUD compass gives the direction of the nearest uncharted signal (T-149)
- `ULFGameHUDWidget` now prints the absolute cardinal bearing of the nearest uncharted discovery site with its distance (`uncharted signal NE 120m`), same N/NE/E/... mapping as the heading; the site is still not named. Read-only presentation, `LFGameHUDWidget.cpp` (+8/-1).
- Verified: Win64 build (exe 12:40:24); two 2-client 100 s harness runs **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS. Discovery self-check skipped in both because clients joined after 45/56 s, beyond the existing 10 x 2 s retry cap (KI-039); the exe 12:20:50 run still holds discovery A-D 4/0. Not asserted: rendered HUD pixels. Evidence: `Documentation/AUDITS/2026-12-29-compass-uncharted-bearing.md`, `...-bearing-2.md`.
## 2026-12-29 - discovery self-check survives a slow client join; KI-039 fixed (T-150)
- Raised both discovery self-check retry windows in `LFAutoTestReporter` from 10 x 2 s to 40 x 2 s (80 s): waiting for a character with an uncharted journal, and waiting for a second fresh character for check D. Corrected the exhausted-warning text accordingly. Test-only change (`LFAutoTestReporter.h/.cpp`).
- Verified on exe 13:22:40: standard 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS, discovery self-check **A-D 4/0**. Manual 50 s-delayed-client session: discovery **A-D 4/0** (previously on exe 13:09:41 the same setup hit D skip at the 20 s second-fresh cap). KI-039 is Resolved in KNOWN_ISSUES. Evidence: `Documentation/AUDITS/2026-12-29-discovery-80s-waits.md`, `2026-12-29-discovery-slow-join-80s.md`.
## 2026-12-29 - full-survey completion bonus paid once per character (T-152)
- `ALFDiscoverySite::Discover` now pays a **200-credit / 500-XP completion bonus** when a character charts every discovery site in the world, on top of the last site's 40 / 150. New `SurveyCompletionCreditReward` / `SurveyCompletionXpReward`; the per-character journal gate prevents repeat payments and the bonus fires again only if the world later gains more sites and the new last one is charted.
- Added discovery self-check E: a client journal pre-filled with 8 of 9 sites scans the last and must receive site reward + bonus (credits +240, XP +650), then journal and credits are restored. Verified exe 13:44:02: 2-client harness **26/26 gates PASS**, authority **19/0**, discovery self-check **5/0** (`completed the survey (9/9 sites) - bonus xp 500, credits 200`; `check E pass ... credits 40 -> 280, xp 150 -> 800`). Not asserted: a dedicated on-screen toast (credits/XP and log only). Evidence: `Documentation/AUDITS/2026-12-29-survey-completion-bonus.md`.
## 2026-12-29 - new capstone contract: The Whole Basin (T-154)
- Added the sixth mission `mission_whole_basin` ("The Whole Basin", "Survey every discovery site in the Basin") after The Long Survey, paying **150 credits / 300 XP**. The server-side predicate counts `ALFDiscoverySite` actors and succeeds when the character's journal reaches the total. `LFMissionComponent.cpp` only for the feature (+ includes `EngineUtils.h`, `LFDiscoverySite.h`).
- Updated `LFMissionChainTest.cpp` to require at least six contracts and that the chain ends with `mission_whole_basin`. Verified: exe 17:18:26; Unreal automation **10/10 tests Success, exit 0** including `LivingFrontier.Missions.ChainContract`; 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check A-E 5/0, mission panel PASS. Not asserted: runtime completion of The Whole Basin by a real character (definitions/order only in the contract test). Evidence: `Documentation/AUDITS/2026-12-29-whole-basin-mission.md`.
## 2026-12-29 - runtime verification for The Whole Basin completion and reward (T-155)
- Added discovery self-check F (`LFAutoTestReporter.cpp`, +66; `LFMissionComponent.h` include): on the second client it adds the five prerequisite missions, fills the journal, captures credits/XP, calls `EvaluateNow()`, and asserts `mission_whole_basin` completed with credits +150 and XP +300; missions, journal and credits restored (XP not restored on the ephemeral client).
- Verified exe 17:43:08: 2-client harness **26/26 gates PASS**, authority **19/0**, mission panel PASS, discovery self-check **A-F 6/0**; log `discovery check F pass ... (credits 40 -> 190, xp 800 -> 1100)`, `complete - 6 passed, 0 failed`. Report: `Documentation/AUDITS/2026-12-29-whole-basin-mission-runtime.md`.
## 2026-12-29 - full-survey completion is announced in chat as FRONTIER (T-157)
- When a character completes the survey, `ALFDiscoverySite::Discover` calls `ALFChatRelay::AnnounceSystem` with `<name> charted every discovery site in the Basin.` (PlayerState name, or actor name fallback), shown in the shared chat relay like world-event notices. `LFDiscoverySite.cpp` (+7 lines, two includes).
- Discovery check E now also asserts the announcement (relay `AcceptedCount` +1, newest line Speaker FRONTIER and text contains `charted every discovery site`), included in `bSurveyDone` (+13/-3 in `LFAutoTestReporter.cpp`). Verified on exe 19:27:14 (built with `-NoUBA` after UBA's low-memory link-retry loop; KI-004 updated): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-F 6/0**; log `LF Chat: [SYSTEM] Krishna-7AD0BAA54C09 charted every discovery site in the Basin.`. Not asserted: the specific line on remote clients' chat HUDs. Evidence: `Documentation/AUDITS/2026-12-29-survey-chat-announcement.md`.
## 2026-12-29 - mission completions are announced in chat as FRONTIER (T-159)
- Every mission completion now announces `<name> completed the contract: <title>.` in the shared chat relay as a FRONTIER system line (`LFMissionComponent::EvaluateNow`; PlayerState name or actor fallback). `LFMissionComponent.cpp` adds `GameFramework/PlayerState.h` and `LFChatRelay.h` includes (+7 lines).
- Discovery check F now also asserts the announcement for The Whole Basin (relay `AcceptedCount` +1, newest line Speaker FRONTIER and text contains `The Whole Basin`), included in `bMissionDone` (+13/-3 in `LFAutoTestReporter.cpp`). Verified exe 20:03:26 (built with `-NoUBA`): 2-client harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-F 6/0**; log shows `LF Chat: [SYSTEM] ... completed the contract: The Whole Basin.` plus normal-play First Light announcements. Not asserted: remote client chat HUD rendering of the specific lines. Evidence: `Documentation/AUDITS/2026-12-29-mission-chat-announcement.md`.
## 2026-12-29 - new mission Beacon of Hope: build an Aether Beacon (T-160)
- Added mission `mission_beacon_of_hope` ("Beacon of Hope", "Build an Aether Beacon"), after The Long Survey and before The Whole Basin, paying **120 credits / 250 XP**. Predicate: any construction-complete `ALFStructure` of type Beacon owned by the character's id. The Whole Basin now requires Beacon of Hope. `LFMissionComponent.cpp` (+29/-1, `LFStructure.h` include); `LFMissionChainTest.cpp` requires at least seven contracts.
- Added discovery check G: pre-completes first five missions, spawns a temporary owned `structb_...` Beacon, calls EvaluateNow, asserts mission completion +120/+250 and a FRONTIER chat line for Beacon of Hope, then destroys the probe and restores missions/credits. Check F prereq list now includes Beacon of Hope. Verified exe 21:12:43 (`-NoUBA`): Unreal automation **10/10**, 2-client harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**; log `Beacon of Hope completed ... +120 credits, +250 XP`, `LF Chat: [SYSTEM] ... completed the contract: Beacon of Hope.`, `discovery check G pass ... credits 40 -> 160, xp 1100 -> 1350`. First harness run on this exe skipped discovery (clients joined after 104 s) but was 26/26. Not asserted: remote UI rendering, dedicated-server build. Evidence: `Documentation/AUDITS/2026-12-29-beacon-of-hope-mission-2.md` (passing), `...-mission.md` (late join).
## 2026-12-29 - scaling re-validation on exe 21:12:43: 5 and 10 real clients pass (T-161)
- 5-client 100 s harness: 5/5 joined after 8 s, every client 156 ticks, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0** (`2026-12-29-scaling-5client-current-exe.md`).
- 10-client 100 s harness: 10/10 joined after 43 s, clients 250-251 ticks, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0** (`2026-12-29-scaling-10client-current-exe.md`).
- Both on listen-server exe 21:12:43 (includes T-160 and the other agent audio/LFPlayerController WIP in the shared tree at build time). Not re-run this round: 15-client (prior 26/26 pass on exe 07:44:02, T-125) and 25-client (KI-004). Dedicated-server target remains blocked (KI-007).
## 2026-12-29 - map shows the nearest uncharted signal as a `?` marker (T-162)
- `ULFMapWidget` now plots the nearest uncharted `ALFDiscoverySite` as an orange `?` marker (with its distance in the legend, `?  Nearest uncharted signal  -  N m`) and hides it when every site is charted. Hint text and legend title (`SITES & SIGNALS`) updated; charted numbered sites/structures/beacons/kiosks/players unchanged. `LFMapWidget.h` (+1), `LFMapWidget.cpp` (+35/-3), presentation only.
- Verified exe 22:22:26 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, map panel PASS. Not asserted: rendered map pixels/marker text. Evidence: `Documentation/AUDITS/2026-12-29-map-nearest-uncharted.md`.
## 2026-12-29 - HUD compass gives bearings for the respawn beacon and supply kiosk (T-164)
- `ULFGameHUDWidget` now prints cardinal bearings for the nearest owned Aether Beacon (`respawn beacon NE 120m`) and nearest supply kiosk (`supply kiosk SW 80m`), same 8-sector mapping as the heading and the uncharted-signal fragment. `LFGameHUDWidget.cpp` (+22/-4), read-only.
- Verified exe 22:43:59 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale probe PASS. Not asserted: rendered HUD pixels/bearing strings. Evidence: `Documentation/AUDITS/2026-12-29-compass-beacon-kiosk-bearings.md`.
## 2026-12-29 - regression gate on exe 22:43:59: automation 10/10 and backend 6/6 (T-165)
- Unreal automation suite re-run on exe 22:43:59: **10 test(s), 10 Success, 0 failed, exit 0**, including `LivingFrontier.Missions.ChainContract` (seven-mission chain).
- Backend suites: `node Tests/run_backend_suites.mjs` -> **6 suites passed, 0 failed** (integration persistence/economy/trade/characters/missions; security authorization probe), exit 0. No code change this round. Evidence: `Documentation/AUDITS/2026-12-29-regression-gate-automation-backend.md`. Not re-run in this gate: 5-/10-client scaling (last on exe 21:12:43, T-161), 15/25-client (KI-004), dedicated-server target (KI-007).
## 2026-12-29 - HUD objectives block shows the last completed contract and reward (T-167)
- HUD objectives block now ends with `Last contract: <title> (+N credits, +M XP)` from `GetCompletedMissions().Last()` and the authored mission definitions. `LFGameHUDWidget.cpp` (+20, `LFMissionComponent.h` include), read-only.
- Verified exe 23:13:35: 2-client harness rerun **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale PASS. First run on this exe failed In-game trade plus 6 chained gates due to the partner's First Light reward (+25 credits) landing mid-check; trade itself correct; recorded as KI-040, rerun passed. Not asserted: rendered HUD pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-last-contract-2.md` (passing), `...-hud-last-contract.md` (race run).
## 2026-12-30 - KI-040 fixed: trade check flushes and pauses mission ticks (T-169)
- `ArmTradeSelfCheck` now calls `EvaluateNow()` on both parties' mission components before snapshotting credits and disables their ticks during the check; `PollTradeSelfCheck` re-enables both on every exit. This prevents a concurrent First Light (+25) reward from failing the exact +1 trade delta. `LFAutoTestReporter.cpp` only (+36), test-harness fix.
- Verified exe 01:14:51 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, In-game trade PASS (offerer 110 -> 109, partner 70 -> 71). Intermediate exe 23:53:38 with only the EvaluateNow flush also passed 26/26. KI-040 moved to Resolved. Evidence: `Documentation/AUDITS/2026-12-30-ki040-trade-mission-pause.md`.
## 2026-12-30 - HUD compass shows the nearest own outpost (T-170)
- Compass now appends `nearest outpost NE 120m` for the nearest construction-complete non-Beacon `ALFStructure` owned by the character (return-home hint); uses replicated structure actors because the settlement registry array is not replicated. `LFGameHUDWidget.cpp` (+41), read-only.
- Verified exe 01:47:49 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale PASS. Not asserted: rendered HUD pixels/bearing string. Evidence: `Documentation/AUDITS/2026-12-30-compass-nearest-outpost.md`.
## 2026-12-30 - new settlement founding announced in chat as FRONTIER (T-172)
- `ALFSettlementRegistry::RegisterStructure` now calls `ALFChatRelay::AnnounceSystem` when a new settlement is founded: `<founder> founded a new settlement in the Basin.` `LFSettlementRegistry.cpp` only (+5, `LFChatRelay.h` include).
- Verified exe 02:08:03 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**; log shows `LF Settlement: 'settlement_1_1' founded by ...` then `LF Chat: [SYSTEM] ... founded a new settlement in the Basin.` Not asserted: the line rendered on remote clients' chat HUDs. Evidence: `Documentation/AUDITS/2026-12-30-settlement-founded-announcement.md`.
## 2026-12-30 - scaling re-validation on exe 02:08:03: 5 and 10 real clients pass (T-173)
- 5-client 100 s harness: 5/5 joined after 6 s, ticks 129-130, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**.
- 10-client 100 s harness: 10/10 joined after 56 s, ticks 277-280, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**.
- Both on listen-server exe 02:08:03 (T-172 build). Not re-run this round: 15-client (prior 26/26 on exe 07:44:02, T-125), 25-client (KI-004), dedicated-server target (KI-007). Evidence: `Documentation/AUDITS/2026-12-30-scaling-5client-exe0208.md`, `...-10client-exe0208.md`.
## 2026-12-30 - HUD objectives block shows the next available contract (T-174)
- HUD objectives now append `Next contract: <title> - <objective>` for the first incomplete mission whose prerequisite is complete (none when all are complete or the next is locked), after the Last contract line. `LFGameHUDWidget.cpp` (+14), read-only.
- Verified exe 02:44:58 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale PASS. Not asserted: rendered HUD text/pixels. Evidence: `Documentation/AUDITS/2026-12-30-hud-next-contract.md`.
## 2026-12-30 - character sheet shows contracts completed N / total (T-175)
- Character sheet STATS now prints `Contracts completed: N / total` from `GetCompletedMissions().Num()` and `GetMissionDefs().Num()`, after `Structures built`. Includes `LFMissionComponent.h`, `LFCharacterSheetWidget.cpp` (+3), read-only.
- Verified exe 03:12:50 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, character sheet probe PASS. Not asserted: rendered sheet pixels. Evidence: `Documentation/AUDITS/2026-12-30-character-sheet-contracts.md`.
## 2026-12-30 - 15-client scaling revalidation on exe 03:12:50 not cleared (T-177)
- Run 1: **15/15 clients joined** after 63 s, client ticks 323-338, **authority 19/0**, **discovery self-check A-G 7/0**, 15/15 write refusals; but **In-game trade FAILED** with `need two connected players with ready, saved persistence (found 0)` after its retry window, and 6 chained gates did not run (19/26). Likely the trade check's 20 x 1 s wait is too short while 15 clients' persistence settles; not confirmed by a rerun.
- Run 2 was invalid: harness saw 15 welcomed then 0 Join succeeded and all gates failed; `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs` was removed mid-run, consistent with a concurrent cook/packaging by the other agent.
- Latest verified scaling remains 5-/10-client 26/26 on exe 02:08:03 (T-173); prior 15-client pass on exe 07:44:02 (T-125). KI-042 records the trade-check wait issue. Evidence: `Documentation/AUDITS/2026-12-30-15client-revalidation-not-cleared.md`, plus both raw reports.
## 2026-12-30 - KI-042 fixed: trade check waits up to 150 s; 15-client scaling PASS (T-179)
- `ArmTradeSelfCheck` now waits up to 150 s (was 20 s) for two players with ready, saved persistence, so slow 15-client startups no longer expire the trade gate. `LFAutoTestReporter.cpp` only (+4/-1). KI-042 moved to Resolved.
- Verified exe 10:35:21 (built with `-NoUBA`): 2-client harness **26/26**, authority **19/0**, discovery **A-G 7/0**; **15-client 100 s harness 26/26 gates PASS**, 15/15 joined after 42 s, ticks 201-203, authority **19/0**, discovery **A-G 7/0**, In-game trade PASS. Not asserted: >15 clients (KI-004), dedicated-server build (KI-007). Evidence: `Documentation/AUDITS/2026-12-30-ki042-150s-trade-wait.md`, `2026-12-30-scaling-15client-exe1035.md`.
## 2026-12-30 - private player messages: `/tell` with server routing and a 27-gate 2-client pass (T-182)
- `LFChatWidget` accepts `/tell <name> <message>` (aliases `/whisper`, `/w`; quoted names with spaces). The local pawn sends `ServerWhisper`; `ALFChatRelay::SubmitPrivate` validates lengths, rejects self/offline targets, normalises text, shares the public chat rate limiter, resolves the online player by display name on the server, and routes client-only `ClientPrivateMessage` RPCs to recipient and sender. Messages appear locally as `[PM] you -> Name: ...` or `[PM] Name -> you: ...`; they are not added to the replicated public relay or archive, and no PM text is logged. Incoming private lines from a locally muted speaker are hidden.
- Verified on Win64 exe 11:22:13 (built with `-NoUBA`; the tree also held the other agent's in-progress HUD/art WIP): 2-client 100 s harness **27/27 gates PASS** including the new `Client->client private message RPC` gate, authority **19/0**, discovery **A-G 7/0**, trade PASS; full Unreal automation **11/11** including `LivingFrontier.Chat.TellCommand`. Limits: private lines are session-local (no persistence/archive or offline delivery), no unread/sound notification while chat is closed, duplicate display names go to the first match, and 15-client was not rerun with the new gate (last pass T-179 on exe 10:35:21). Evidence: `Documentation/AUDITS/2026-12-30-private-message-tell.md`.
## 2026-12-30 - private chat `/reply`, T-182 integrity follow-up, and a harness run not cleared (T-186)
- `/reply <message>` and `/r <message>` reply to the last delivered private counterparty; the widget tracks that target only for delivered PMs (incoming or outgoing, after mute filtering) and routes through the same `Whisper` -> `ServerWhisper` path. Missing target/message and oversized input produce local usage errors; the hint and `/help` list it. Server, relay and persistence are unchanged.
- T-182 follow-up `f714e02` restores the three `ALivingFrontierCharacter::Whisper`/`ServerWhisper` cpp definitions (27 lines) omitted by the T-182 commit during the concurrent index race; header blobs had declared them and the exe 11:22:13 harness was built from the working tree that still had them. After the fix the build was up to date (exe 11:56:30) and full automation was 11/11.
- Verified on Win64 exe 12:09:48 (built with `-NoUBA`; tree also held the other agent's HUD/world/art WIP): full Unreal automation **12/12 Success** including `LivingFrontier.Chat.ReplyCommand`; log `.git/chat_reply_automation.log`. **2-client 100 s harness on this exe NOT cleared**: 17 PASS / 10 FAIL; first failure `RPC PROBE FAILED - probe armed but no authoritative harvest arrived (harvests stayed 1)` at node V(-9161.74,-5392.00,130.00), which chained off demolish, trade, chat/PM wire probes and sprint. 2/2 clients joined, authority checks 19/0 and discovery A-G 7/0 still logged. The failure was before chat gates and `/reply` only runs on chat input; the tree also held uncommitted world/HUD WIP (`LandingBasin.umap`, `LFBlockoutGenerator`, `LFGameHUDWidget`, art assets). Latest passing harness remains T-182 exe 11:22:13 (27/27). Evidence: `Documentation/AUDITS/2026-12-30-private-message-reply.md`.
## 2026-12-30 - T-186 harness triage: both pawns fall through the terrain WIP; four runs all 17/27 (T-189)
- Run 4 on rebuilt exe **12:57:57** (after terrain assets 12:54:09/12:55:04): 2-client harness again **17/27** (2/2 joined, authority 19/0, discovery A-G 7/0); same RPC-probe failure; server log `LivingFrontierCharacter_2147482081` at `V(X=-8991.74, Y=-5392.00, Z=-2190.15)`, then Z -826.59, -4.75, -1615.53, target none. Still falling through terrain; T-186/T-189 not cleared. No chat/world code changed; report `2026-12-30-private-message-reply-rerun3.md`.
- Reproduced the T-186 harness failure three times on exe 12:09:48: `2026-12-30-private-message-reply.md` (first run), `...-rerun.md`, `...-rerun2.md` (the last after the `SM_BasinTerrain`/`LandingBasin.umap` mtimes 12:27:46/12:28:10). Every run: 17 PASS / 10 FAIL, same `RPC PROBE FAILED - probe armed but no authoritative harvest arrived (harvests stayed 1)` at `V(X=-9161.74, Y=-5392.00, Z=130.00)`, 2/2 clients joined, authority **19/0**, discovery **A-G 7/0**, client `Interact()` shots 1-4 fired; demolish/trade/trade-wire/chat/private-message/chat-refusal/sprint chained off.
- Root cause: server `LF ServerInteract` logs show the probe pawn at `Z=36.46`, then `-1322.13`, `-181.09`, `-2285.84`, and the other pawn at negative Z, all resolving `'none'` - both players are falling through the world. The other agent's uncommitted world WIP removed the old ground slab in `LFBlockoutGenerator.cpp` (diff at 11:41) and the new `SM_BasinTerrain`/`LandingBasin.umap` (12:27-12:28) does not yet hold the pawns. Not chat/`/reply`; no chat or world code was changed in this triage. Build at 12:38 exit 0, exe stayed 12:09:48.
- Status: T-186/T-189 harness gate **NOT cleared - blocked on concurrent terrain WIP**. `/reply` automation remains **12/12** on exe 12:09:48. Next: rebuild after the terrain collision is finished and rerun the 2-client harness; a 27/27 result clears T-186. Latest verified multiplayer remains T-182 on exe 11:22:13 (27/27).
## 2026-12-30 - private-message HUD toast when chat is closed (T-192)
- An accepted incoming private message now shows a 5 s HUD toast while chat is closed (`PRIVATE MESSAGE from <name>`, message text, `[Enter] opens chat`). `ULFChatWidget::ReceivePrivateMessage` returns false for an incoming line hidden by local mute; `ALFPlayerController::ClientPrivateMessage_Implementation` shows the toast only for accepted incoming PMs while chat is not open, via `GetHUD()` -> `ALFLandingHUD::GetHUDWidget()` -> `ULFGameHUDWidget::ShowPrivateMessageToast`. The HUD reuses the existing discovery/respawn toast area and has a pure `FormatPrivateMessageToast` formatter.
- Verified on Win64 exe 13:44:04 (built with `-NoUBA`; tree also held the other agent's uncommitted world/backend WIP): full Unreal automation **13/13 Success** including `LivingFrontier.UI.PrivateMessageToast`; log `.git/private_toast_automation.log`. First build attempt hit `LNK1104` while another headless `LivingFrontier` process held the exe; build succeeded after it exited.
- 2-client harness not rerun after this change: terrain/world WIP unchanged (`LandingBasin.umap` 12:55:04, `SM_BasinTerrain.uasset` 12:54:09); T-190 exe 12:57:57 run was 17/27 with pawns falling. T-186/T-189 harness gate remains blocked. Limits: transient text-only toast (5 s), no unread count/persistence, muted senders suppressed, no toast while chat is open. Evidence: `Documentation/AUDITS/2026-12-30-private-message-hud-toast.md`.
## 2026-12-30 - 2-client harness 27/27 on exe 13:59:24 after spawn-pad fix (T-194)
- The other agent added a hidden spawn-pad fallback in `LFBlockoutGenerator.cpp` (shared working tree, uncommitted at report time) and built exe **13:59:24**. The 2-client 100 s harness passed **27/27 gates**, authority **19/0**, discovery **A-G 7/0**, RPC probe PASS (`ServerInteract` at Z=98.15 hits `LFResourceNode_2147482194`; harvests 1 -> 2), all trade/chat/private-message wire gates PASS, all panel probes PASS, world event chat PASS. Report `Documentation/AUDITS/2026-12-30-private-message-reply-terrainfix.md`.
- This clears T-186/T-189/T-192 harness gates (previous 17/27 runs were both pawns falling through the terrain WIP). T-187/T-190 remain the other agent's rows. No code was changed in this task (docs/evidence only). Caveat: spawn-pad/terrain assets uncommitted at HEAD `f62498f`; the pass is on exe 13:59:24. Latest automation **13/13** on exe 13:44:04; latest 15-client T-179 exe 10:35:21 (26/26); 25-client KI-004; dedicated server KI-007.
## 2026-12-30 - environment art foundation: atmosphere, terrain heightfield, tiling regolith ground (T-195)
- Map environment (make_landing_basin.py): `SkyAtmosphere` (dusty ground albedo), movable atmosphere sun (8.0, soft 1.1° source, 600 m shadow distance, volumetric scattering 1.6), `SkyLight` with **RealTimeCapture**, volumetric `ExponentialHeightFog` (0.018 / falloff 0.22 / max 0.90), unbound `PostProcessVolume` (exposure bias +0.35, bloom 0.45, AO 0.65 r220, vignette 0.28, saturation 1.06, contrast 1.04). Black-void sky and crushed shadows gone.
- Terrain: new authored `SM_BasinTerrain` — 960 m × 960 m heightfield, 201×201 verts / 80,000 tris, exactly Z=0 inside r≤205 m (every node/site/creature/bench/kiosk stays valid), smoothstep ramp into a 14–55 m crater rim with a saddle toward spawn bearing 35°, outer ground rising to the edge so the horizon is closed by terrain. Vertex-colour dust/rock tint; 8 m world-planar UVs. Imported with `CTF_UseComplexAsSimple` + `allow_cpu_access` (in `import_assets.py`), verified via probe (`simple=0`, flag=3).
- Textures/material: new `Art/Source/generate_textures.py` (stdlib only) writes seamless `T_Regolith_BC` (512² sRGB) + `T_Regolith_N` (512² normal) from periodic domain-warped fBm; imported to `/Game/Art/Textures`; new `M_Terrain` (TextureSample × VertexColor → BaseColor, normal, roughness 0.92, specular 0.30). The first world-position-UV graph rendered a constant texel (flat taupe) and was replaced by mesh UVs.
- `LFBlockoutGenerator.cpp`: removed the flat 400 m ground cube; added hidden 40 m spawn-pad collider at Z=0 (terrain collision bulk data streams in async on a cooked build — without the pad the spawn pawn free-fell to Z=−2388 and was recovered once); workbench + both kiosks spawn at Z=0 (were hovering 55 cm).
- Verified on exe 13:59:24: cook 494 packages (cooked map/mesh/textures refreshed — the stale cooked tree was why the 12:09–12:50 harness runs had no terrain); headless dev-exe `.git/art_ground_test2.log` 0 recoveries, authority 19/0, demolish 3/0; 2-client 100 s harness `.git/harness_art1.md` **27/27 gates PASS**, authority 19/0; cooked dev-exe `-lfvisualqa` 5 frames 1280×720 inspected (vision analysis: sky gradient + rim hills + mottled ground, props grounded; rating ≈5–6/10 spawn frame vs blockout 3/10). Limits: stylized early prototype, KI-011 stays open; planar UV stretch + visible tiling (KI-043); no clouds/weather; 80k-tri complex collision perf not measured; `Dist/Windows` NOT repackaged; screenshots not human-inspected. Audit `Documentation/AUDITS/2026-12-30-atmosphere-terrain-art-foundation.md`.
- Second pass: rebuilt `SM_AlienTree` (forks + 5 canopy lobes, 604 tris) and `SM_Rock` (4 lobes, 1280 tris); textures 768² (+256 octave, normal strength 13); sun 11 / skylight 0.8 / fog 0.024 for contrast. Re-imported, map rebuilt, re-cooked 494 packages (`.git/cook_art2.log`), visual QA `.git/lfqa_env6.log`; headless `.git/art_ground_test3.log` 0 recoveries / 19-0 / demolish 3-0 and 2-client harness `.git/harness_art2.md` **27/27 PASS**.
## 2026-12-30 - 15-client scaling revalidated on exe 13:59:24: 27/27 gates, 15/15 joined after 56 s (T-196)
- 15-client 100 s harness on exe **13:59:24** (spawn-pad/terrain code now committed as T-195 `e9d051d`): **27/27 gates PASS**, 15/15 `Join succeeded` after 56 s startup wait, client ticks 270-271, authority **19/0**, discovery **A-G 7/0**, 15/15 client inventory writes refused; RPC probe PASS (`LFResourceNode_2147482194`, harvests 1 -> 2), trade PASS (`offerer 1887 -> 1886, partner 70 -> 71`), all trade/chat/private-message wire probes and panel probes PASS, world event chat PASS. Report `Documentation/AUDITS/2026-12-30-scaling-15client-exe1359.md`.
- Latest 15-client pass (previous T-179 exe 10:35:21, 26/26); validates the private-message wire gate and terrain/spawn-pad fix at 15 clients. 2-client 27/27 on the same exe (T-194); full Unreal automation **13/13** on exe 13:44:04 (T-192). Not asserted: >15 clients (25-client KI-004), dedicated-server target (KI-007). No code changed in this task.
## 2026-12-30 - full Unreal automation 13/13 on exe 13:59:24 (T-198)
- Full automation on exe **13:59:24** (T-195 terrain/spawn-pad + T-192 private-message HUD toast): **13/13 Success**, exit 0, 14:31. 6 Chat, 2 Client, 1 Missions, 3 Networking, 1 UI (PrivateMessageToast). Log `.git/automation_exe1359.log`; report `Documentation/AUDITS/2026-12-30-automation-exe1359.md`.
- Supersedes the earlier 13/13 on exe 13:44:04 for build currency. Same-exe harness: 2-client 27/27 (T-194), 15-client 27/27 (T-196), authority 19/0, discovery A-G 7/0. No code changed; >15 clients (KI-004) and dedicated-server target (KI-007) remain not asserted.
## 2026-12-30 - packaged 2-client harness 27/27 on the actual Dist\Windows cooked build (T-200)
- `multiplayer_harness.ps1` gains optional `-ExePath`, `-CookedLogsPath`, `-MapPath`; dev defaults unchanged. Run against `Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe` with `/Game/Maps/LandingBasin?Listen`: **27/27 gates PASS**, 2/2 clients joined after 0 s, ticks 119/119, authority **19/0**, RPC probe PASS, In-game trade PASS, chat/private-message wire probes PASS, all panel probes and world event chat PASS. Report `Documentation/AUDITS/2026-12-30-packaged-2client-harness.md`.
- Packaged exe SHA-256 equals the dev exe (`74DD7C86...818CF0`). Closes the T-199 limit for 2-client packaged verification; 15-client remains dev-exe only (T-196). First packaged attempt failed to bind because `$MapPath?Listen` evaluated empty; fixed to `${MapPath}?Listen` before the passing run. No C++/asset code changed. Limits: 25-client KI-004; dedicated-server target KI-007.
## 2026-12-30 - UI render fix (all 12 UMG widgets were invisible) + HUD capture + kiosk/crystal/fog pass (T-212)
- **Found:** `ALFVisualCapture` was extended with a `bShowUI=true` HUD shot (KI-044) and the frame showed no HUD. Root cause (KI-046): all 12 `ULF*Widget` classes built `WidgetTree->RootWidget` in `NativeConstruct()`, which UE 5.7 calls from `OnWidgetRebuilt()` **after** `RebuildWidget()` (UserWidget.cpp:1179) has already returned an empty `SSpacer` for a null root — every widget object existed and ticked (`LF HUD: first tick` logged) while rendering nothing. Fix: renamed the 12 widgets' `NativeConstruct()` override to `NativeOnInitialized()` (`Initialize()` calls it at :175 before `RebuildWidget`).
- **Verified** exe **16:44:24** (Editor 61.96 s + Game 33.66 s): dev-exe `-lfvisualqa` `.git/lfqa_env10.log` → 6 shots, 1280×720 full frame (forced via `UGameUserSettings` when unattended; letterbox gone), `LFQA_06_spawn_hud.png` shows HUD text (Ferrite Shard/Medkit, Health, Stamina, Level, Credits, NEXT WORLD EVENT, Survey Scanner, Sites charted, Heading, OBJECTIVES, Next contract, loaded seq, controls); headless `.git/art_ground_test4.log` 0 recoveries, authority 19/0, demolish 3/0; 2-client 100 s harness `.git/harness_art3.md` **27/27 PASS**.
- **Art (KI-045 a-d):** `SM_VendorTerminal` kiosk mesh (96 tris) used by `LFVendorTerminal`, old sign cube hidden — two box kiosks and floating cyan squares gone; crystal emission cut (M_Crystal 1.9→0.55; ferrite 2.0→0.55; glow 4.0→1.3; eye 5.0→1.6; visor 2.5→1.2), bloom 0.22 → crystals no longer clipped white; fog 0.030 → visible aerial haze (shot 04); sun 9.5 / skylight 1.05 / bias 0.12; M_Terrain macro sample 0.115×UV Lerp 0.45 (tiling improved, KI-043 not closed); import clears `/Game/Art/Meshes` and rebuilds 21 M_* instances + 9 meshes; cook 498 pkgs.
- **Not verified:** the other 11 panels + the main menu (now visible on a normal launch) have no screenshot yet; HUD text sits over bright geometry without a backing panel and the controls line clips at 1280×720; package `Dist/Windows` still exe 13:59:24 (predates this fix); tree variety/shadow consistency/slope moiré open; 80k-terrain perf unmeasured. Audit `Documentation/AUDITS/2026-12-30-umg-empty-widget-fix-hud-capture.md`.
## 2026-12-30 - packaged refresh of the T-212 candidate + packaged verification (T-214)
- `Dist\Windows` repackaged 17:39 from the 17:08:54 exe (pak 17:39): exe SHA-256 equals the dev exe; first package with the UI render fix (T-212) and art pass. Previous package kept as `Dist\Windows_2026-12-30_1715_prev`.
- Packaged verification from `.git/pkg212_*.log`: `-lfaccounttest` PASS (create `char_cacd1ef422d8`, save seq 2); `-lfvisualqa` 7 shots (06 HUD, 07 inventory panel, ui=yes) into `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`; `-lfautotest` headless 0 Fatal/Ensure, world restored 9 structures / 9 settlements seq 2456, authority 19/0, build 4/0, demolish 3/0, discovery 3/0 (A-C; D skipped single-process), First Light + Foothold, Aether Bloom + Salvage Rush.
- Not asserted: packaged 2-client harness (last 27/27 exe 13:59:24, T-200); the packaged frames not re-reviewed with vision analysis; packaged headless does not self-terminate. Audit `Documentation/AUDITS/2026-12-30-packaged-refresh-t212.md`.
- Baseline re-verified at session start: backend 8 suites / 0 failed; Unreal automation 13/13 Success on exe 17:08:54 (`.git/automation_baseline.log`); working tree clean at `c087f77` (branch `feat/phase0-foundation`, 310 commits ahead of origin).
## 2026-12-30 - all 12 UMG panels + main menu screenshot-verified; HUD/panel fixes (T-217)
- `LFVisualCapture` gains `ELFCapturePanel` and 10 new shots (08_map, 09_crafting, 10_social, 11_character_sheet, 12_settlement, 13_mission, 14_settings, 15_trade, 16_chat, 17_main_menu); `ApplyPanel` closes all 12 panels via `ALFPlayerController::Close*` then opens the shot's one. `-lfvisualqa` now captures 17 frames (`.git/lfqa_panels6.log`, exe 19:53:34); all ten new frames reviewed with vision analysis and transcribe correctly (SURVEY MAP, WORKBENCH / CRAFTING, PLAYERS IN THIS WORLD, CHARACTER SHEET, SETTLEMENTS & STRUCTURES, FRONTIER CONTRACTS, SETTINGS, TRADE, chat transcript, THE LIVING FRONTIER main menu).
- Fixes from that review: HUD legend split into two lines (was clipped after `M map |` at 1280x720); 1px dark glyph outline on HUD labels (a translucent UBorder was tried, auto-sized to the legend line, covered ~60% of the frame, reverted); mission panel no stray `|` on Beacon of Hope / The Whole Basin; chat hint shortened to one visible line; crafting disabled buttons use a dark Disabled brush + white label (measured contrast 2.36 -> 3.79:1).
- Verified: Build Both OK, exe 19:53:34; Unreal automation **13/13 Success** (`.git/automation_exe1953.log`); peer T-216 2-client harness 27/27 on exe 19:16:48 (has these widget changes except the final button pass, `.git/harness_r134.md`).
- Still open: panels overlap the left HUD column; `loaded seq 1` HUD line; low-contrast trade fields/main-menu placeholders; map field has no grid/terrain; social panel text still says guilds are not implemented (backend exists, no UI). Audit `Documentation/AUDITS/2026-12-30-all-panels-visual-verification.md`.
## 2026-12-30 - Frontier Guilds in-game panel (G) (T-220)
- New `ULFGuildWidget` (G): MY GUILD (`lf_guild_my`: name [TAG], leader, members+roles), CREATE OR JOIN (name/tag inputs, Create guild, Join guild by tag, Leave my guild), GUILD DIRECTORY (`lf_guild_list` rows, tag->id, 10 s auto-refresh, Refresh), Close (G / Esc).
- Plumbing: `ALFPlayerController` Toggle/Open/CloseGuild + `Guild` action = G; `ServerGuildRpc` (Server, Reliable, WithValidation; allowlist of the 7 `lf_guild_*` ids, payload <= 512) -> server-side `ULFPersistenceComponent::CallBackendRpc` (this player's Nakama session) -> `ClientGuildReply` -> client inbox polled by the widget. HUD legend adds `G guild`; social panel text points to G; `LFVisualCapture` shot 18_guild_panel; automation test `LivingFrontier.Social.GuildWidgetHelpers`.
- Verified exe 20:51:57: Unreal automation **14/14 Success** (`.git/automation_guild2.log`); `-lfvisualqa` **18 shots** (`.git/lfqa_guild.log`), LFQA_18 shows real backend answers (`Not in a guild...`, `No guilds yet - create the first one.`) via the full ServerGuildRpc round trip; HUD legend line 2 with `G guild` not clipped.
- Not asserted: scripted click test of create/join/leave; kick not exposed (backend member list has no userId); placeholder contrast; panel/HUD overlap; guilds are backend-only state (no world replication). Audit `Documentation/AUDITS/2026-12-30-guild-panel-in-game.md`.
## 2026-12-30 - Frontier Exchange in-game panel (P) + shared backend RPC (T-223)
- New `ULFMarketWidget` (P): wallet line, SELL (item/count/price, List item for sale), BUY (numbered browse rows, buy by number), MY LISTINGS (status rows, cancel by number), Refresh, Close (P / Esc), 30 s auto-refresh while open.
- `ServerGuildRpc` generalised to `ServerBackendRpc` (allowlist 7 `lf_guild_*` + 5 `lf_market_*`, payload <= 512), `ClientBackendReply` / `ConsumeBackendReply`; server overwrites acting identity fields (`characterId`, `buyerCharacterId`, `sellerUserId`) with its own ids and calls `ReloadAfterTrade()` after a settled market list/buy/cancel. Controller Toggle/Open/CloseMarket, `Market` action = P, Escape closes it; HUD legend `P exchange`; capture shot 19_market_panel; automation test `LivingFrontier.Social.MarketWidgetHelpers`.
- Verified exe 21:47:00: Unreal automation **15/15 Success** (`.git/automation_market.log`); `-lfvisualqa` **19 shots** (`.git/lfqa_market.log`), LFQA_19 shows a real open listing from the dev stack and `You have no listings yet.`; LFQA_18 guild panel still shows real status after the refactor.
- Not asserted: scripted click test of list/buy/cancel (incl. the post-buy ReloadAfterTrade); raw seller GUID in rows; placeholder contrast; panel/HUD overlap. Audit `Documentation/AUDITS/2026-12-30-market-panel-in-game.md`.
## 2026-12-30 - dark input-field style for every text input (T-225)
- New `LFWidgetStyle.h` helper `LFApplyDarkInputStyle` (dark background brushes + pale foreground) applied to all 9 `UEditableTextBox` inputs in 5 widgets: main menu (email/password/new pilot), chat input, trade give/request, guild (3), market (5).
- Verified exe 23:01:23: automation 15/15 (`.git/automation_inputstyle.log`); `-lfvisualqa` 19 shots (`.git/lfqa_inputstyle.log`, 23:06); vision review: main-menu and guild inputs are dark fields with light placeholders. Not asserted: typed text / hover / focus colours. Audit `Documentation/AUDITS/2026-12-30-dark-input-style.md`.
## 2026-12-31 - guild kick from the panel + member userId in publicGuild (T-232)
- Backend: `publicGuild()` members now include `userId`; module v9 (`lf_health.version` 9, log line v9), Nakama restarted (healthcheck 200). Guild smoke **57/57** (new userId check); dev-stack runner **8 suites / 268 checks / 0 failed**.
- `ULFGuildWidget`: KICK A MEMBER (LEADER ONLY) section (member-number input + Kick member button); numbered member rows; `ParseMyGuildMembers`, `ParseMemberNumber`, `BuildKickPayload`; `OnKickClicked` sends `lf_guild_kick` via the existing `ServerBackendRpc` allowlist; helper test extended.
- Verified exe 00:37:13: automation **15/15** (`.git/automation_kick.log`); `-lfvisualqa` 19 shots (`.git/lfqa_kick.log`) - LFQA_18 shows the kick section, layout clean.
- Not asserted: scripted two-account kick from the panel (backend permissions covered by the guild smoke). Audit `Documentation/AUDITS/2026-12-31-guild-kick-ui.md`.
## 2026-12-31 - remote-client guild/market identity fix + client guild probe (T-235)
- **Bug fixed**: guild/market mutation handlers refused on remote clients because `CharacterId` is empty on the disabled client copy of the persistence component (only the listen host worked). Removed the 4 local guards; `ServerBackendRpc` already overwrites the acting ids server-side. Added `ServerBackendRpc` request/reply/validation logs and a `CallBackendRpc` refusal warning.
- New client-side GuildProbe (LFAutoTestReporter, 36-47 s) opens the real guild panel and drives its own Create + Leave buttons on both remote clients (`ProbeRunAction`/`ProbeGetStatus`/`ProbeGetMyGuildText`/`ProbePumpReplies` on `ULFGuildWidget`; the pump is needed because UMG does not tick under -nullrhi). Harness gate `Guild panel create/leave round trip` -> **28 gates**.
- Verified exe 01:32:40: 2-client harness **28/28 all checks passed** (`.git/harness_guildprobe3.md`), both clients create `Probe Guild [Q86D7]`/`[Q20C7]` and leave (disbanded); automation 15/15; `-lfvisualqa` 19 shots (`.git/lfqa_probe.log`).
- Not asserted: market list/buy/cancel click path probe; guild join/kick click paths. Audit `Documentation/AUDITS/2026-12-31-remote-client-guild-probe.md`.
## 2026-12-31 - Frontier Exchange client probe: browse + list/cancel on a remote client (T-237)
- LFAutoTestReporter MarketProbe (49-57 s): opens the market panel with P, checks the browse read round trip, reads the carried Ferrite Shard count from the wallet line (`ULFMarketWidget::ParseWalletCount`), lists 1 FerriteShard @ 999999 through the panel's own List button, checks MY LISTINGS `[open]`, cancels row 1 through the Cancel button and checks the refund; logs SKIPPED (not FAILED) when carrying 0. Probe hooks on `ULFMarketWidget`, `GetMarketWidget()`.
- Harness gate `Market panel read round trip` -> **30 gates**. Verified exe 01:51:40: 2-client harness **30/30 all checks passed** (`.git/harness_marketprobe.md`): client 1 `Listed FerriteShard x1 for 999999 credits.` -> `Listing cancelled - 1 item(s) returned to your pack.`; client 2 browse PASS + SKIPPED (carried 0); guild gate still PASS. Automation 15/15 (`.git/automation_marketprobe.log`).
- Not asserted: the buy click path; list/cancel requires a carried Ferrite Shard (client 2 had none). Audit `Documentation/AUDITS/2026-12-31-market-panel-probe.md`.
## 2026-12-31 - HUD v2 (T-246): panel column, bars, F1 controls overlay, scale-aware anchoring
- Rebuilt `ULFGameHUDWidget` after the T-245 image review called the HUD a wall of text: left column of three dark translucent panels with one shared width (380 logical px) - VITALS (LV/XP/CREDITS header + XP fill, HEALTH and STAMINA readouts + bars, `Ferrite n | Medkit n [H]`, scanner state), NAV (heading, two nearest bearings one per line, `SITES x / n charted`), OBJECTIVES (`done / total`, next two incomplete steps, `(+N more)`, `CONTRACT <title> [L]`) - plus a shortcut pill (`[F1] Controls | [Esc] Settings | [Enter] Chat`). Custom `UBorder` bars (health 12 / stamina 8 / xp 5 px fills) with the existing red flash.
- World event line moved to a centred top pill (amber while active, dim countdown between); `PersistText` ("loaded seq N") hidden for normal Ready sessions, always shown under `-lfautotest` or when persistence is not Ready. Prompt/toast/banner/help/archive positioned by `UpdateAnchoredLayout()` in logical pixels so the 1.3x accessibility scale keeps them on screen.
- F1 opens a controls overlay (`ToggleControlsHelp`, `ALFPlayerController::ToggleHudHelp/IsHudHelpOpen`, `BindKey(EKeys::F1)`), centred 800x540 panel, 22 hand-wrapped lines; new reporter probe (34-36 s, simulated F1 via InputKey) -> harness gate `HUD controls overlay (F1)` (30 gates); `LFVisualCapture` shot 20_controls_overlay (20 shots).
- Shared-tree build fix: `LFGuildWidget.cpp` JSON helper names collided with `LFMarketWidget.cpp` in a UBT unity blob (C2084); renamed with a `Guild` prefix, no behaviour change.
- Verified: Build Both OK (exe 13:55:10); Unreal automation 15/15 Success (`.git/automation_hud2.log`); `-lfvisualqa` 20 shots exit 0 (`.git/lfqa_hud7.log`), image review of `LFQA_06_spawn_hud.png` (three panels, shared right edge, no clipped text), `LFQA_20_controls_overlay.png` (centred, all lines inside, nothing wrapped) and `LFQA_08_map.png` (unchanged); 2-client 100 s harness **30/30 gates PASS** (`.git/harness_hud1.md`), authority 18 passed / 0 failed, 0 fatal/ensure. Not verified: 1.3x HUD screenshot, human play pass, packaged build (`Dist\Windows` exe 02:22:39 predates this change). Residuals as KI-049. Audit `Documentation/AUDITS/2026-12-31-hud-v2-redesign.md`.
## 2026-12-31 - centre reticle + floating target marker (T-247)
- `ULFGameHUDWidget` gains a centre reticle (8x8 dark backing + 4x4 dot, amber while a target is traced) and a floating label pill above the traced object naming it (Ferrite Node / Workbench / structure type / Supply Terminal / Ferrite Cache Kiosk / discovery site name); placed per tick from `ProjectWorldLocationToScreen` converted to the logical canvas (`(viewportX / localSlateX) * HudScale`), hidden when nothing is traced or behind the camera.
- Verified: Build Both OK (exe 14:39:37); `-lfvisualqa` 20 shots exit 0 (`.git/lfqa_hud9.log`), `LFQA_06_spawn_hud.png` reticle pixels confirmed (bright 2x2 centre inside a dark ~6x5 patch at x 637-642, y 357-362; a bare 0.6-alpha white dot had measured invisible, +10 luma); automation 15/15 Success (`.git/automation_hud3.log`); 2-client 100 s harness **30/30 gates PASS** (`.git/harness_hud2.md`), authority 18 passed / 0 failed. Not verified: the marker pill in a rendered frame (no capture vantage puts the pawn inside interact range), human feel pass, packaged build (Dist exe 02:22:39 predates T-246/T-247). Audit `Documentation/AUDITS/2026-12-31-reticle-target-marker.md`.
## 2026-12-31 - settings CONTROLS list synced + target marker observed in a rendered frame (T-248)
- `LFSettingsWidget.cpp` controls block updated from the stale 3-line legend to 5 lines (Ctrl crouch, Shift+B Aether Beacon, guilds/market/players/sheet/settlements/contracts, F1 controls overlay), single-space pipes <= 69 chars so the auto-sized panel keeps its width.
- Verified exe 15:05:33: Build Both OK; `-lfvisualqa` 20 shots exit 0 (`.git/lfqa_hud10.log`), LFQA_14_settings transcribes all five lines and the panel is not clipped; automation 15/15 Success (`.git/automation_hud4.log`); 2-client 100 s harness **30/30 gates PASS** (`.git/harness_hud3.md`), authority 18 passed / 0 failed. LFQA_14 also shows the T-247 target-marker pill ("Habitat") rendered at the projected position of a habitat structure (dimmed behind the translucent settings panel) and LFQA_06 reticle pixels are confirmed again in this run. Not verified: an unobstructed marker frame. Audit addendum `Documentation/AUDITS/2026-12-31-reticle-target-marker.md`.
## 2026-12-31 - acquisition / IP / commercial registers (T-249)
- New docs, all grounded in repo facts and marking gaps MISSING rather than inventing data: `Documentation/IP_REGISTER.md` (ownership, AI-assisted asset register, third-party components to verify, chain-of-title gaps), `Documentation/RISK_REGISTER.md` (R-01..R-16 tied to KIs), `Documentation/COMMERCIAL_READINESS.md` (what is demonstrable, missing release gates, store-prep checklist, unvalidated pricing arithmetic, $0 actual infra spend), `Documentation/ACQUISITION_DATA_ROOM_INDEX.md` (12 categories -> paths or MISSING).
- `Documentation/ROADMAP.md` truth-sync (Economy: Frontier Exchange panel P/T-223; Social: guilds panel G/T-220/kick T-232); `README.md` links the registers. Docs only; no code, no test runs.
## 2026-12-31 - three more authored discovery sites: 9 -> 12 (T-250)
- `LFBlockoutGenerator.cpp` adds `Site_Ember_Causeway` (0 deg / 12200 cm), `Site_Lantern_Grove` (320 deg / 6500 cm), `Site_Tidefall_Grotto` (170 deg / 19000 cm) with original lore. All site totals are dynamic (actor iteration), so no other code changed.
- Verified exe 15:59:30: Build Both OK; automation 15/15 Success (`.git/automation_sites.log`); 2-client 100 s harness **30/30 gates PASS** (`.git/harness_sites.md`), authority 18 passed / 0 failed; server log `12 discovery sites.`, discovery self-check A-G 7 passed / 0 failed, full-survey completion announced. Limits: shared site actor visuals, lore text only. Audit `Documentation/AUDITS/2026-12-31-three-more-discovery-sites.md`.
## 2026-12-31 - expired trade offer refunds escrow on accept (T-251)
- Backend module v10: `lf_trade_accept` on an expired pending offer now runs `refundExpiredTrade` (same CAS writes as `lf_trade_cancel`, status `expired`, economyRevision bump, items returned) and answers `trade_expired` ("the escrow was refunded to the offerer"); failure cases (inventory full / conflict) keep the old cancel advice.
- Verified: `node --check` OK, Nakama restarted (healthcheck 200); default backend suites **8 suites passed, 0 failed**; new `Tests/Integration/nakama_trade_expiry_slow.mjs` (waits the real 300 s TTL, not in the default runner) **12 passed, 0 failed** (`.git/trade_expiry_slow.log`) - escrow 200 cr + FerriteShard 1 taken, accept after 302 s refunds to 500 cr / Shard 1 / rev 2, bob untouched, retry `trade_not_pending`. Limits: no background sweeper for untouched offers; refund refused if the offerer's pack is full. `ECONOMY_DESIGN.md` updated. Audit `Documentation/AUDITS/2026-12-31-expired-trade-escrow-refund.md`.
## 2026-12-31 - Deep Survey contract (8-contract chain) + KI-052 art-cook harness regression (T-252)
- `LFMissionComponent.cpp`: `mission_deep_survey` ("Deep Survey", survey 8 sites, prereq `mission_long_survey`, 130 cr / 220 XP) inserted before `mission_beacon_of_hope` (prereq now `mission_deep_survey`). `LFAutoTestReporter.cpp` prereq lists for discovery checks F/G gain the new id.
- Verified exe 18:46:58: Build Both OK; automation **15/15** incl. ChainContract on 8 contracts (`.git/automation_deep.log`); harness discovery self-check **7 passed, 0 failed** (check F The Whole Basin, check G Beacon of Hope) - but the harness run was **20/30**: the concurrent art cook landed mid-run (18:39) and the client pawn depenetrated to Z=70,098 at spawn plus the RPC probe at the ferrite node resolved `StaticMeshActor_1` (new scenery collider). Recorded **KI-052**; not caused by T-251/T-252; last clean 30/30 was exe 15:59:30 (`.git/harness_sites.md`). One-line compile fix applied to the concurrent agent's in-flight `LFGameHUDWidget.cpp` (`SetShadowColorAndOpacity` takes FLinearColor) - left uncommitted with their WIP. Audit `Documentation/AUDITS/2026-12-31-deep-survey-contract.md`.
## 2026-12-31 - KI-052 root cause: star dome box collider; fixed in tree, re-verify after art pass (T-253)
- Root cause: `SM_StarDome` (1 m sphere, `LF_StarDome` actor scaled x700) got the standard BOX collider -> 1,400 m blocker -> pawns depenetrated to Z~70,098 at spawn and `ServerInteract` hit `StaticMeshActor_1`. Fix in the working tree (uncommitted with the art WIP): `NO_COLLISION_ASSETS = {"SM_StarDome", "SM_DustMote"}` in `Art/Source/import_assets.py`. Re-import + cook OK (`.git/import_ki052.log`, `.git/cook_ki052.log`): the Z~70,098 depenetration is gone.
- The following harness (`.git/harness_ki052_fix.md`) was 19/30 for a second, transient reason: the concurrent 18:57/19:19 map rebuild has no active blockout generator (no `landing basin spawned` log; `authority self-check skipped - no resource node in world`; `RPC probe skipped ... 0 considered`; pawns fall to Z~-2,900). KI-052 stays open until the art pass settles and a fresh cook + 2-client harness returns to 30/30. Audit `Documentation/AUDITS/2026-12-31-ki052-star-dome-collision.md`.
## 2026-12-31 - KI-052 closed: harness back to 30/30 (T-253)
- 2-client 100 s harness on exe 19:12 + cook 19:20: **30/30 gates PASS** (`.git/harness_ki052_b.md`), authority self-check 17/18 passed 0 failed, 0 out-of-world recoveries, `landing basin spawned ... 12 discovery sites`. The art pass's 19:19 map rebuild restored the `LF_BlockoutGenerator` actor; the star-dome `NO_COLLISION_ASSETS` fix (import_assets.py, uncommitted with the art WIP) removed the Z~70,098 spawn depenetration. KI-052 Resolved in KNOWN_ISSUES.
## 2026-12-31 - packaged candidate 19:43 verified 30/30 (T-254)
- `package_windows.ps1` -> RunUAT BUILD SUCCESSFUL, exit 0 (`.git/package_1900.log`); `Dist\Windows\LivingFrontier.exe` 19:43.
- **Packaged 2-client 100 s harness 30/30 gates PASS** (`.git/harness_pkg_1943.md`), 2/2 welcomed, authority 18 passed / 0 failed. First package with T-246..T-250 + T-252 + T-253 + current art cook. Owed: packaged `-lfvisualqa`, soak, RELEASE_CHECKLIST packaged-version refresh. Audit `Documentation/AUDITS/2026-12-31-package-1943-verification.md`.
## 2026-12-31 - packaged visual QA on candidate 19:43 (T-254)
- `-lfvisualqa` on `Dist/Windows/LivingFrontier/Binaries/Win64/LivingFrontier.exe`: 20 shots, exit 0 (`.git/lfqa_pkg1943.log`). Pixel probes on `LFQA_06_spawn_hud.png` confirm HUD v2 panel (luma 76), world-event banner (85) and reticle (bright 2x2, 239, inside dark patch at 638-641 x 357-362) render in the package; `LFQA_20_controls_overlay.png` present. Vision review of the packaged set unavailable at the time (tool returned no-support) - owed; soak on the package not re-run.
