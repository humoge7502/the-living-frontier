# 2026-12-30 - Rendered 2-client harness: 27/27 gates with real rendering; remote-client HUD ticks and basin respawn toast (T-211)

## Why

T-205 verified the HUD tick and respawn toast in a single rendered listen server, and T-209 in
a manual rendered 2-process session (not the full gate suite). The 2-client harness previously
always passed `-nullrhi`, where UMG never ticks. This adds a `-Rendered` switch so the complete
27-gate harness can run with the real renderer and the HUD ticking in all three processes.

## What changed

- `Tools/build-tools/multiplayer_harness.ps1`: new `-Rendered` switch (default **off** -
  unchanged headless `-nullrhi`). When set, `-nullrhi` is omitted from `$commonArgs` (server
  and clients run `-windowed -ResX=640 -ResY=480` with the real renderer); doc comment added.

## Run

- Dev exe **16:44:24** - the other agent's rebuild at 16:44:24, built while their UMG
  widget-tree fix (T-212) was already in the working tree (widget `.cpp/.h` modified 16:41:36;
  committed 17:04:45 as `b356b1f`). The exe also carries the T-205 HUD diagnostics.
  `multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -Rendered -ReportPath
  .git/harness_r133_rendered.md` (report timestamp 16:47:56).
- A `LivingFrontier` process from the other agent was running when this started; the harness's
  standard "stop stale game processes" step stopped it.

## Result (`.git/harness_r133_rendered.md`): **27 PASS / 0 FAIL**

- Clients connected: 2 `Join succeeded`; replication client 1 = tick 110, client 2 = tick 109;
  authority **19/0**; client inventory writes refused 2/2; RPC probe PASS (client-originated
  `ServerInteract` harvest); demolish RPC PASS; in-game trade PASS; all trade wire probes,
  chat wire, private-message wire, sprint wire PASS; all panel/settings/HUD-scale probes PASS;
  world event chat PASS.
- **All three logs have exactly one `LF HUD: first tick with character ... (respawn count 0)`
  line** - UMG HUD ticks in every rendered process:
  - server `11.15.58:763` `LivingFrontierCharacter_2147482358` (host)
  - client1 `11.16.04:178` `LivingFrontierCharacter_2147482361` (local pawn, authority=0, local=1)
  - client2 `11.16.11:574` `LivingFrontierCharacter_2147482311`
- **Respawn toasts in rendered play:**
  - host: `11.16.06:782 LF HUD: respawn toast shown (Aether Beacon)` after authority check 14
    (`... respawned at its Aether Beacon 'structb_328_229_400' ...`).
  - **remote client1**: `11.17.22:649 LF HUD: respawn toast shown (basin landing site)`; the
    server log shows its pawn `LivingFrontierCharacter_2147482098` (server copy of client1's
    pawn) `died at V(X=-7777.28, Y=7020.73, Z=175.15) and respawned at the basin spawn (health
    110)` at `11.17.22:640` - so a remote client's rendered HUD shows the basin branch too.
  - client2: no toast line (its pawn did not die in this run).
- **0** `Fatal error` / `Ensure condition` lines in all three logs.

## Limits

- Dev exe 16:44:24 only (other agent's build with the T-212 UMG fix in the working tree) - the
  packaged exe is still 13:59:24 and predates the HUD diagnostics and UMG fix; the packaged
  2-client harness (headless, T-200) remains the packaged evidence.
- Three rendered processes at 640x480 windowed on the dev GPU (RTX 5050 laptop); 100 s / 2
  clients; **no frame-rate or GPU-memory measurement** and no visual inspection of the windows.
- The client1 death is recorded by the engine only as the result (likely a predator kill); the
  cause was not investigated.
- The default headless path of the harness was not re-run after this edit; the switch only
  appends `-nullrhi` when `-Rendered` is absent (the default args array is otherwise unchanged).

## Postscript (17:05, corrected 17:12) - which binary had the UMG fix

After these runs the other agent found (T-212, commit `b356b1f` at 17:04:45) that all 12 all-C++
UMG widgets were rendering an empty spacer: trees were built in `NativeConstruct`, which runs
*after* `UUserWidget::RebuildWidget` had already taken `WidgetTree->RootWidget` (UE 5.7), so the
objects ticked and the probes/booleans passed while nothing was visible. T-212 moves the tree
build to `NativeOnInitialized`.

Timing: the widget fix landed in the working tree at **16:41:36** (`LFGameHUDWidget.cpp/.h`
mtime) and the other agent rebuilt the Game exe at **16:44:24**; the T-212 commit followed at
17:04:45. This T-211 harness run started after that rebuild (report 16:47:56), so it ran exe
**16:44:24**, which **already contained the UMG tree fix** - the HUDs of the server and both
clients would have rendered. (T-205 at 16:11 and T-209 at 16:37 ran on the earlier 16:05:57 exe
before the fix, so those are HUD code-path/tick evidence only; their widgets were invisible.)

No pixels were read in any of these runs: the toast was verified through the `ShowRespawnToast`
log line, not by viewing a screenshot. A visual HUD-on capture after T-212 remains the check
(the other agent's T-212 visual QA).
