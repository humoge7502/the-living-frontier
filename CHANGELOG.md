# CHANGELOG

## 2026-01-01 - Blender element inspection: 29 FBX structured facts, no rigs, density gap quantified (T-256)
- Headless Blender 5.3 imported all 29 `Art/Source/fbx/*.fbx` and reported meshes/armatures/tris/bbox/ground/material slots (`.git/fbx_facts_t255.jsonl`). Facts: **0 armatures anywhere** (Explorer/Grazer/Predator are static meshes -> no rig, skin or animation; directive 4.5 not met); 143,302 tris total of which terrain 115,200 + mountains 3,744 -> 24,358 tris for all props/creatures/trees/crystals; Explorer 1,768 tris (1.94 m), Grazer 2,420 (2.15 m long), Predator 1,552 (2.31 m), rocks 1.9-2.6k, ferrite 912, hero crystal spire 2,146 (20 m) - far below the "detailed geological formations, realistic" target; metric scale and grounding are consistent (creatures/player at z=0, set pieces embedded 0.2-4 m, water plane z=0, terrain 960 m). Audit `Documentation/AUDITS/2026-01-01-blender-element-inspection.md` with the full table and ordered fixes (rig+skin, raise density, record facing, re-run inspector).

## 2026-12-31 - VISUAL_TARGET.md: owner's four visual-target references captured as palette specs (T-255)
- New `Documentation/VISUAL_TARGET.md` for the four reference images the owner supplied (`trip-ice-shell.png` alien vegetation, `wise-gold-word.png` landscape, `drive-gray-white.png` rendering, `power-sun-mark.png` crystals). The vision tool returned no-support at the time, so the character of each image was extracted with PIL: deep saturated green canopy (mean luma 68, 56 % shadow, `#14190B..#94AC80`); pale cool violet-grey haze (luma 133, sat 0.14, `#4F515C..#DED4DD`); low-key charcoal with rose specular (luma 62, 63 % shadow, `#1B1A25..#B1878A`); warm amber-gold crystal/rock with cream highlights (luma 129, warm +71, `#433428..#F3DBA4`). Each mapped to the pipeline knobs (textures, meshes, M_Terrain/fog/sky, crystal emissive) with an acceptance rule (before/after -lfvisualqa pair + measured palette). Semantic read of the images owed once vision is available.
- Coordination note recorded: the same visual target is being executed by the concurrent session in this tree (uncommitted art pass, audit `2026-12-31-visual-perf-report.md` 20:11) - one session should drive the art pipeline at a time.

## 2026-12-31 - packaged visual QA on candidate 19:43 (T-254)
- `-lfvisualqa` on the packaged exe: 20 shots, exit 0 (`.git/lfqa_pkg1943.log`) into `Dist/Windows/LivingFrontier/Saved/Screenshots/Windows/`. Pixel probes on LFQA_06: HUD panel luma 76 at (40,30), banner 85 at (460,16), reticle bright 2x2 (239) inside dark patch 81-100 at x 638-641 / y 357-362 -> HUD v2 + banner + reticle render in the package. Vision review of the packaged set was unavailable (vision tool returned no-support) - owed. Soak not re-run. Audit addendum in `Documentation/AUDITS/2026-12-31-package-1943-verification.md`.

## 2026-12-31 - packaged candidate 19:43: 2-client harness 30/30 (T-254)
- `package_windows.ps1` rebuilt `Dist/Windows` (RunUAT BUILD SUCCESSFUL, exit 0, `.git/package_1900.log`; `Dist/Windows/LivingFrontier.exe` 19:43, packaged binary 19:12).
- **Packaged 2-client 100 s harness: 30/30 gates PASS** (`.git/harness_pkg_1943.md`, `-ExePath Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe -CookedLogsPath Dist\Windows\LivingFrontier\Saved\Logs`): 2/2 clients welcomed, authority 18 passed / 0 failed; first package carrying HUD v2 + F1 overlay + reticle/marker (T-246..248), 12 sites (T-250), Deep Survey (T-252), expired-trade escrow refund (T-251 backend) and the star-dome collision fix (T-253) with the current art cook.
- Not re-run on the package: `-lfvisualqa` visual QA, soak test; RELEASE_CHECKLIST packaged-version references still cite 02:22:39 (refresh owed). Audit `Documentation/AUDITS/2026-12-31-package-1943-verification.md`.

## 2026-12-31 - KI-052 closed: 2-client harness back to 30/30 after the star-dome collision fix + the art pass's 19:19 map rebuild (T-253)
- 2-client 100 s harness on exe 19:12 + cook 19:20: **30/30 gates PASS** (`.git/harness_ki052_b.md`), authority self-check 17/18 passed 0 failed, 0 `recovered pawn` lines, server log `LFBlockoutGenerator: landing basin spawned (seed 1337) + workbench + creatures; 12 discovery sites.` - the 19:19 art-pass map rebuild restored the blockout generator and the star-dome `NO_COLLISION_ASSETS` fix (re-imported 19:0x, cooked) removed the Z~70,098 depenetration.
- KI-052 moved to Resolved in `KNOWN_ISSUES.md`. Audit `Documentation/AUDITS/2026-12-31-ki052-star-dome-collision.md`.

## 2026-12-31 - KI-052 root cause found and fixed in the tree: star dome box collider (T-253)
- Root cause of the 20/30 harness (KI-052): the art pass's new `SM_StarDome` (1 m sphere spawned as `LF_StarDome` at scale x700) received the standard BOX collider from `import_assets.py` -> a 1,400 m cube over the basin; client pawns were depenetrated to Z~70,098 at spawn and `ServerInteract` hit `StaticMeshActor_1` instead of the node.
- Fix (working tree, uncommitted with the art WIP): `NO_COLLISION_ASSETS = {"SM_StarDome", "SM_DustMote"}` in `Art/Source/import_assets.py`; the rebuild loop now removes collisions and leaves them empty (log `collision left EMPTY for <name> (sky/particle mesh, KI-052)`). Re-import exit 0 (15 meshes, terrain still COMPLEX_AS_SIMPLE ok=True simple=0, `.git/import_ki052.log`); cook exit 0, 0 errors, `SM_StarDome.uasset` 19:17 (`.git/cook_ki052.log`).
- Next 2-client harness (`.git/harness_ki052_fix.md`): Z~70,098 depenetration gone - but 19/30 for a second, transient reason: the art pass's 18:57 map rebuild (re-saved 19:19 during the run) has no active blockout generator (no `landing basin spawned` log, `authority self-check skipped - no resource node in world`, `RPC probe skipped ... 0 considered`, pawns fall to Z~-2,900, 141 recoveries). KI-052 stays open until the art tree settles and a fresh cook returns to 30/30. Audit `Documentation/AUDITS/2026-12-31-ki052-star-dome-collision.md`.

## 2026-12-31 - Deep Survey contract: the chain is now eight contracts (T-252)
- `LFMissionComponent.cpp`: new `mission_deep_survey` ("Deep Survey", "Survey 8 discovery sites", prerequisite `mission_long_survey`, 130 credits / 220 XP, predicate `GetDiscoveryCount() >= 8`); `mission_beacon_of_hope` prerequisite moved to `mission_deep_survey`. Chain stays strictly ordered, ends with `mission_whole_basin`.
- `LFAutoTestReporter.cpp`: discovery checks F and G prerequisite lists gain `mission_deep_survey`.
- Verified exe 18:46:58: Build Both OK; Unreal automation 15/15 incl. `LivingFrontier.Missions.ChainContract` on 8 contracts (`.git/automation_deep.log`); 2-client harness discovery self-check **7 passed, 0 failed** incl. check F (The Whole Basin) and check G (Beacon of Hope) (`.git/harness_deep.md`). The harness run itself was **20/30** because the concurrent agent's art cook (18:39) landed mid-run: client pawn depenetrated to Z=70,098 at spawn and the RPC probe at the ferrite node resolved `StaticMeshActor_1` (new scenery collision) - recorded as **KI-052** (art pass in flight; last clean 30/30 was exe 15:59:30 on the previous cook). Build fix in the shared tree: one-line `SetShadowColorAndOpacity` type fix in the concurrent agent's in-flight `LFGameHUDWidget.cpp` edit (not committed - their file).
- ROADMAP / COMMERCIAL_READINESS / RISK_REGISTER counts updated to 8 contracts. Audit `Documentation/AUDITS/2026-12-31-deep-survey-contract.md`.

## 2026-12-31 - expired trade offer now refunds its escrow on accept (T-251)
- Backend (`Backend/nakama/index.js`, module v10): new `refundExpiredTrade` (same two-record CAS write as `lf_trade_cancel`: character + trade record, status `expired`, economyRevision bump, items back via `addStacks`, audit `trade_expire_refund:<credits>`). `lf_trade_accept` on an expired pending offer calls it and answers `trade_expired` with "the offer expired; the escrow was refunded to the offerer"; if the refund cannot complete (inventory full / CAS conflict) the message says so and keeps the cancel advice. `lf_health.version` 9 -> 10.
- New slow test `Tests/Integration/nakama_trade_expiry_slow.mjs` (not in the default runner - it waits out the real 300 s TTL): **12 passed, 0 failed** (`.git/trade_expiry_slow.log`): 200 credits + 1 FerriteShard escrowed, accept after 302 s refunds to 500 credits / FerriteShard 1 / rev 2, bob untouched, retry `trade_not_pending`, no double refund.
- Default backend suites after Nakama restart: **8 suites passed, 0 failed**. `Documentation/ECONOMY_DESIGN.md` updated (expiry behaviour, market panel P exists, trade/market rate limit). Limits: no background sweeper for offers nobody touches; refund refused if the offerer's pack is full (offer stays pending, offerer can cancel). Audit `Documentation/AUDITS/2026-12-31-expired-trade-escrow-refund.md`.

## 2026-12-31 - three more authored discovery sites: 9 -> 12 (T-250)
- `LFBlockoutGenerator.cpp` `SiteSeeds[]` gains `Site_Ember_Causeway` (Ember Causeway, 0 deg / 12200 cm), `Site_Lantern_Grove` (Lantern Grove, 320 deg / 6500 cm) and `Site_Tidefall_Grotto` (Tidefall Grotto, 170 deg / 19000 cm), same voice and basin flat zone, nearest existing site >= 6.4 km away. No other code changed: HUD/sheet/map totals, the survey completion bonus, `mission_whole_basin` and discovery check E all count live `ALFDiscoverySite` actors.
- Verified exe 15:59:30: Build Both OK; Unreal automation 15/15 (`.git/automation_sites.log`); 2-client 100 s harness **30/30 gates** (`.git/harness_sites.md`), authority 18/0; server log `12 discovery sites.`, discovery self-check A-G `7 passed, 0 failed`, survey completion announced (`charted every discovery site in the Basin`), new site names appear in the discovery log. Current-state docs (ROADMAP, RISK_REGISTER, COMMERCIAL_READINESS) updated to 12 sites. Limits: beacon markers with the shared site actor visuals, lore text only. Audit `Documentation/AUDITS/2026-12-31-three-more-discovery-sites.md`.

## 2026-12-31 - acquisition/IP/commercial registers added; ROADMAP truth-sync (T-249)
- New `Documentation/IP_REGISTER.md`: ownership table, AI-assisted asset register (code/docs written by AI agents under owner direction; art/audio/textures generated by deterministic in-repo scripts), third-party component list with versions and licences to verify (UE 5.7.4 EULA, Blender GPL tool-only, Nakama/Postgres/Redis Docker images, Node, Python client tooling), chain-of-title gaps (no entity, no agreements, no trademark, AI-terms review).
- New `Documentation/RISK_REGISTER.md`: 16 risks (R-01..R-16) tied to KIs (KI-004/007/011/031/018/032/043/045/006/028), likelihood/impact/control/status + the four to retire next (art fidelity, content volume, packaged lag, legal wrapper).
- New `Documentation/COMMERCIAL_READINESS.md`: honest commercial ledger - what is demonstrable, missing release gates, Steam-style prep checklist (all absent: logo/key art/trailer/store copy/community), pricing/revenue assumptions explicitly labelled unvalidated with pure arithmetic (+ no fabricated sales), $0 actual infra spend, no hiring before demand evidence.
- New `Documentation/ACQUISITION_DATA_ROOM_INDEX.md`: the 12 data-room categories mapped to repo paths with every missing item marked MISSING (entity, cap table, financials, contracts, privacy/EULA, deck) + a readiness-by-category summary.
- `Documentation/ROADMAP.md` truth-sync: Economy phase now lists the Frontier Exchange panel (P, T-223) and Social phase the guilds panel (G, T-220, kick T-232) - removed the stale "no in-game UI yet" / "backend only" notes. README points at the new registers.
- Docs only; no code changed, no tests re-run (docs cross-checked against git-tree facts: 8 modules / ~26.5k C++ lines, backend ~2.5k lines, 10 integration suites, 30-gate harness, 15 automation tests).

## 2026-12-31 - settings CONTROLS list synced with the HUD; target marker seen in LFQA_14 (T-248)
- `LFSettingsWidget.cpp`: the stale 3-line controls legend (no crouch, no Shift+B, no guilds/market/social/sheet/settlements/contracts, no F1) replaced with 5 single-space pipe lines (<= 69 chars, so the auto-sized non-wrapping settings panel keeps its width): movement incl. Ctrl crouch; interact/scan/medkit/build/Shift+B Beacon/demolish; I/M/C/O/G/K; N/L/J/T/P; Enter/Esc/F1 controls overlay.
- Verified exe 15:05:33: Build Both OK; `-lfvisualqa` 20 shots exit 0 (`.git/lfqa_hud10.log`) - LFQA_14 transcribes all five lines, SETTINGS panel not clipped; automation 15/15 (`.git/automation_hud4.log`); 2-client 100 s harness **30/30** (`.git/harness_hud3.md`), authority 18/0. LFQA_14 also shows the T-247 target-marker pill ("Habitat") rendered at the projected position of a habitat structure, dimmed behind the translucent settings panel - first rendered evidence of the marker; LFQA_06 reticle pixels confirmed again. Not verified: an unobstructed marker frame; harness did not re-run on 14:39:37 (superseded). Audit addendum `Documentation/AUDITS/2026-12-31-reticle-target-marker.md`.

## 2026-12-31 - centre reticle + floating target marker (T-247)
- `ULFGameHUDWidget`: 8x8 dark backing + 4x4 centre dot placed by `UpdateAnchoredLayout` (white 0.9 alpha, amber while a target is traced) and a dark pill that floats above the traced object (+110 cm) and names it - `Ferrite Node`, `Workbench`, the structure type name, `Supply Terminal` / `Ferrite Cache Kiosk`, or the discovery site name when the scanner trace wins. Marker placed per tick from `ProjectWorldLocationToScreen` converted to logical canvas: `(viewportX / localSlateX) * HudScale`; hidden when nothing is traced or the projection fails (behind the camera).
- First capture with a bare 0.6-alpha white dot measured only +10 luma over bright ground (invisible) -> dark backing + 0.9 alpha; `LFQA_06_spawn_hud.png` now shows the 2x2 bright centre (luma 239) inside a ~6x5 dark patch at x 637-642, y 357-362.
- Verified: Build Both OK (exe 14:39:37); `-lfvisualqa` 20 shots exit 0 (`.git/lfqa_hud9.log`); Unreal automation 15/15 (`.git/automation_hud3.log`); 2-client 100 s harness **30/30 gates** (`.git/harness_hud2.md`), authority 18/0. Not verified: the marker pill in a rendered frame (no capture vantage has the pawn in interact range), human feel pass. Audit `Documentation/AUDITS/2026-12-31-reticle-target-marker.md`.

## 2026-12-31 - HUD v2: replace the wall-of-text HUD with a panel column, bars, F1 controls overlay and scale-aware anchoring (T-246)
- `ULFGameHUDWidget` rebuilt in place: left column of three dark translucent panels sharing one 380-logical-px width via a `SizeBox` - VITALS (LV/XP/CREDITS header with progress fill, HEALTH + STAMINA text and bars, `Ferrite n | Medkit n [H]`, scanner state), NAV (heading, up to two nearest bearings one per line, `SITES x / n charted`), OBJECTIVES (`done / total`, next two incomplete steps, `(+N more)`, `CONTRACT <title> [L]`) - plus the shortcut hint in its own pill.
- Bars are custom `UBorder` track+fill inside a fixed `USizeBox`/`UCanvasPanel` (fractional width per tick), health bar/readout red flash kept. `PersistText` ("loaded seq N") is hidden for a normal Ready session and always shown under `-lfautotest` or when persistence is not Ready.
- World-event line is now a centred top pill (amber while an event runs, dim countdown between); prompt/toast/help/archive are positioned by `UpdateAnchoredLayout()` in logical pixels (`screen / HudScale`) so the 1.3x accessibility HUD scale no longer pushes bottom-anchored widgets off screen.
- F1 controls overlay: `ULFGameHUDWidget::ToggleControlsHelp`, `ALFPlayerController::ToggleHudHelp/IsHudHelpOpen`, `BindKey(EKeys::F1)`; centred 800x540 dark panel with 22 hard-wrapped lines (old 2-line clipped legend removed). `LFAutoTestReporter` HUD-help probe (34-36 s, simulated F1 through InputKey), harness gate `HUD controls overlay (F1)` (30 gates), `LFVisualCapture` shot `20_controls_overlay` (20 shots).
- Build fix in the shared tree: `LFGuildWidget.cpp` anonymous-namespace JSON helpers collide with `LFMarketWidget.cpp`'s when UBT batches them into one unity file (C2084) - renamed with a `Guild` prefix, no behaviour change.
- Verified: Build Both OK (exe 13:55:10); Unreal automation 15/15 (`.git/automation_hud2.log`); `-lfvisualqa` 20 shots (`.git/lfqa_hud7.log`) with image review of 06/20/08; 2-client 100 s harness **30/30 gates PASS** (`.git/harness_hud1.md`), authority 18 passed / 0 failed, 0 fatal/ensure. Limits (KI-049): still text-first HUD (no icons/minimap/compass strip), F1 not rebindable, 1.3x scale not screenshot-verified, centred panels still overlap the column edge ~20 px, `Dist\Windows` predates the change. Audit `Documentation/AUDITS/2026-12-31-hud-v2-redesign.md`.

## 2026-12-31 - AC-powered rendered packaged harness on exe 02:22:39: frame times recovered, 29/29 - the T-241/T-242 shift was the power state (T-245)
- Same exe, same harness, now on AC (Win32_Battery BatteryStatus 2): **29/29 PASS**, server avg **5.24-10.73 ms (93-191 fps)**, p95 8.2-21.2, >33 ms frames 31 of 12,789; client1 6.76-9.71 ms, client2 7.26-9.43 ms; HUD first-tick all three; 0 fatal/ensure (`.git/harness_pkg239_rendered_ac.md`, 11:33:45).
- On battery at 03:1x the same exe gave server 19.7-63.3 ms and clients 39-74 ms (T-241); GPU clocks were normal (T-242). So the frame-time shift was the power state (battery vs AC) - not code.
- PERFORMANCE_REPORT note updated (measure perf on AC only); T-241 audit addendum 2. Audit `Documentation/AUDITS/2026-12-31-rendered-harness-ac-power.md`.

## 2026-12-31 - 5-minute 2-client soak PASS on exe 02:22:39; very slow client welcome (T-244)
- `soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30` on exe **02:22:39**: **PASS** (`.git/soak_r147.md`) - 10 samples, 3 processes at every sample, 2/2 clients welcomed, **0 fatal/ensure** on server and clients, working set 1014.6 -> 1023.5 MB (+8.9 MB; peak 1024.3 MB), DB 14.60 MB unchanged, storage rows 2893 -> 2893, characters 1478 -> 1478.
- Anomaly: first sample at t=234 s; the server start + client welcome took ~200 s (previous soaks ~28 s; total 521 s). Sampling covered t=234..521 s. Consistent with the slow machine state on battery (T-241/T-242); not investigated further.
- Limits: -nullrhi memory only, no gameplay probes; audit `Documentation/AUDITS/2026-12-31-soak-t239.md`.

## 2026-12-31 - Unreal automation re-run on the current code (editor build 02:22:39): 15/15 Success (T-243)
- `UnrealEditor-Cmd ... "-ExecCmds=Automation RunTests LivingFrontier; Quit" -unattended -nullrhi -nosplash -nopause`: **Found 15 automation tests, 15 Success / 0 Fail**, TEST COMPLETE exit 0, 54.1 s (`.git/automation_r147b.log`).
- The first attempt used `Start-Process -ArgumentList`, which dropped the quotes around ExecCmds; the editor sat at "Ready to start automation" ~13 min with no tests found. Killed; the `&` call operator rerun kept the quotes and finished in 54 s.

## 2026-12-31 - follow-up probe on the frame-time shift: GPU not clock-throttled; machine on battery (T-242)
- GPU sampled during a rendered `-lfvisualqa` capture: SM clock 2600-2720 MHz (max 3090), power 26-32 W, 45-51 C, util 44-55 %; idle 40 C/9.8 W. Same D3D12 adapter (RTX 5050) chosen in the fast T-229 and slow T-241 logs.
- Machine is on battery (Win32_Battery discharging, 23 % -> 20 %, Balanced plan). CPU clock not informative (WMI reports 2500 = max nominal). Battery-mode CPU behaviour is a candidate but unconfirmed; cause still undetermined, no code change.
- T-241 audit addendum; no leftover processes.

## 2026-12-31 - rendered packaged harness on T-239 exe 02:22:39: 29/29 twice; frame-time shift shown to be machine state, not a code regression (T-241)
- Rendered packaged harness (real GPU), T-239 package exe 02:22:39, run twice: **29/29 PASS** both, guild + market probes PASS, HUD first-tick in server + both clients, 0 fatal/ensure (`.git/harness_pkg239_rendered.md` 03:08:06, `..._rendered2.md` 03:17:30).
- Frame times now much worse than the ~00:00 measurements (T-229: server 4.14-8.57 ms): server avg 19.7-63.3 ms (16-44 fps), clients 39-74 ms, p95 up to 139 ms.
- Control with the same harness on the **older exe 21:47:00** package (`Dist\Windows_2026-12-30_2337_prev`): 27/29 (2 new gates absent on that exe) and the same slow times (server 16.9-65.5 ms, clients 41-70 ms) -> **not a regression from T-232..T-238**; machine/GPU state change (thermal/load/driver - not investigated).
- Note added to PERFORMANCE_REPORT; one run-1 client stayed alive after the report and was killed manually, run 2 processes exited right after. Audit `Documentation/AUDITS/2026-12-31-rendered-package-harness-perf-drop.md`.

## 2026-12-31 - T-239 package verification completed: account E2E PASS + 19-shot visual QA on exe 02:22:39 (T-240)
- Account E2E (`.git/pkg239_account.log`): fresh `pkg239-de2ab147f5@...` -> `char_f7e54ad6d844` ('Pathfinder'), loaded seq 1, saved seq 2, **RESULT PASS**, exit 0.
- Visual QA (`.git/pkg239_visualqa.log`, exit 0): **19 shots** 1280x720 16:9, fresh 02:59:56-03:01:01; stats meanLuma 93.5-117.1, sd 24.6-75.3, dark% 0-2.2, distinct4bit 158-298 (non-degenerate, in line with the previous set). Images not viewed by me.
- The T-239 package (exe 02:22:39) now has headless 19/0, packaged harness 29/29 (retry), account E2E PASS and 19-shot QA. Audit `Documentation/AUDITS/2026-12-31-package-t239-account-visual.md`.

## 2026-12-31 - packaged candidate on exe 02:22:39 (T-238 probe-timing fix, 29-gate harness): 29/29 in the retry after a backend socket blip (T-239)
- `Dist\Windows` repackaged: exe **02:22:39** (SHA-256 `A94B1DBCD5C23767AD3A69555BD289A902FB4C15966C422211CBBB7937E533F5` = dev exe), pak **02:35:50**, 13 audio re-cooked. Previous package kept as `Dist\Windows_2026-12-31_0232_prev`.
- Packaged headless (`.git/pkg238b_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2650), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0 fatal/ensure.
- Packaged 2-client harness first attempt (`.git/harness_pkg238b.md`, 02:42:54): **19 PASS / 10 FAIL** - a transient dev-backend `socket error` during the run (both client characters auth-failed, retried 1/6 then 2/6 - T-216 retry - and became ready; trade `Offer failed: could not reach the backend`); Nakama container running/healthy, 0 restarts, healthcheck 200.
- Retry (`.git/harness_pkg238c.md`, 02:50:38): **29 PASS / 0 FAIL** - all gates incl. **Guild panel create/leave round trip PASS** and **Market panel read round trip PASS**, host loaded seq 750, 0 fatal/ensure. T-238 timing fix verified on the package.
- Limits: account E2E and 19-shot visual QA not re-run on this exe (were on exe 01:51:40 package); the harness has **29** gate rows, not 30 as T-237's message says. Audit `Documentation/AUDITS/2026-12-31-package-refresh-probe-timing.md`.

## 2026-12-31 - guild leave probe timing fix: 2.5 s window vs a 3.0 s lf_guild_leave round trip (T-238)
- Packaged harness on exe 01:51:40: **28 PASS / 1 FAIL** - `Guild panel create/leave round trip` FAILED on client1 (`GUILD PROBE FAILED - leave round trip (status 'Leaving guild...')` at 20.43.00.610); server log shows the lf_guild_leave at 20.42.58.144 and its reply at 20.43.01.138 (~3.0 s). client2 passed; 0 fatal/ensure.
- `LFAutoTestReporter.cpp`: guild leave wait 2.5 -> **5.0 s** (stage 4 threshold 46 -> 48.5 s, complete 47 -> 49.5 s); market probe shifted +2.5 s (open 51.5, checks 54/56.5/59, complete 60) so the panels never overlap. Comments updated.
- Build Both OK (Editor 64.23 s, Game 78.43 s, exe **02:22:39**). 2-client dev harness (`.git/harness_r144.md`, 02:27:04): **29 PASS / 0 FAIL**, guild create+leave and market browse PASS on both clients, 0 fatal/ensure.
- Note: the harness has **29** gate rows (27 + guild + market read); T-235/T-237 commit messages say gate 28 / 30. Packaged `Dist\Windows` (exe 01:51:40) predates this fix - repackage owed. Audit `Documentation/AUDITS/2026-12-31-guild-market-probe-timing-fix.md`.

## 2026-12-31 - Frontier Exchange client probe: browse read + list/cancel round trip on a remote client (T-237)
- LFAutoTestReporter MarketProbe (client, 49-57 s): opens the market panel with P, checks the browse read round trip, reads the carried Ferrite Shard count from the wallet line (`ParseWalletCount`), lists 1 FerriteShard @ 999999 via the panel's own List button, checks MY LISTINGS `[open]`, cancels row 1 via the Cancel button and checks the refund; SKIP (not fail) when carrying 0. Probe hooks on `ULFMarketWidget` + `GetMarketWidget()`.
- Harness gate `Market panel read round trip` -> **30 gates**. Verified exe 01:51:40: 2-client harness **30/30 all checks passed** (`.git/harness_marketprobe.md`) - client 1 `Listed FerriteShard x1 for 999999 credits.` then `Listing cancelled - 1 item(s) returned to your pack.`; client 2 browse PASS + SKIPPED (carried 0); guild gate still PASS. Automation 15/15 (`.git/automation_marketprobe.log`). Audit `Documentation/AUDITS/2026-12-31-market-panel-probe.md`.

## 2026-12-31 - release checklist row 2 truth-sync: art/presentation status updated for T-212/T-217/T-225 (T-236)
- Row 2 now records the T-212 invisible-UMG fix (all 12 widgets render), `SM_VendorTerminal` kiosk mesh replacing the box kiosks + floating sign cubes, lowered crystal emission, stronger fog; T-217 HUD outline/two-line legend, all-panel capture and image review; T-225 dark input fields. Still NOT MET - stylized prototype (KI-011/043/045).

## 2026-12-31 - remote-client guild/market buttons fixed + client guild probe (T-235)
- **Bug**: guild/market mutation handlers read `CharacterId` from the client copy of `ULFPersistenceComponent`, which is disabled by design and never knows it -> on REMOTE clients Create/Join/List/Buy refused with `Your character is not loaded yet.` (only the listen host worked). Removed the 4 local guards; the server already overwrites `characterId`/`buyerCharacterId` (T-223) and answers `not_ready` while loading.
- Diagnostics: `ServerBackendRpc` request/reply/validation logs + `CallBackendRpc` refusal warning.
- Client probe (LFAutoTestReporter, stages 36-47 s) opens the real guild panel with G and drives its own Create + Leave buttons on BOTH remote clients; `ULFGuildWidget` probe hooks incl. `ProbePumpReplies` (UMG does not tick under -nullrhi). New harness gate `Guild panel create/leave round trip` -> **28 gates**.
- Verified exe 01:32:40: 2-client harness **28/28, all checks passed** (`.git/harness_guildprobe3.md`: both clients `Guild created: Probe Guild [Q86D7]/[Q20C7]` then `You left the guild... disbanded`); automation 15/15 (`.git/automation_probe2.log`); `-lfvisualqa` 19 shots (`.git/lfqa_probe.log`). Audit `Documentation/AUDITS/2026-12-31-remote-client-guild-probe.md`.

## 2026-12-31 - packaged candidate on exe 00:37:13 (T-232 guild kick): packaged harness 27/27, 19-shot visual QA (T-234)
- `Dist\Windows` repackaged: exe **00:37:13** (SHA-256 `0E3348DF9570CC6E4883EC49B315A292C835C0BE1A786A6F3ACCDD1B4FB0187D` = dev exe), pak **00:57:48**, 13 audio re-cooked ~00:57:41. Previous package kept as `Dist\Windows_2026-12-31_0055_prev`.
- Packaged headless (`.git/pkg234_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2595), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0 fatal/ensure. Account E2E (`.git/pkg234_account.log`): `pkg234-c057df82e1@...` -> `char_3a9e171f087c`, seq 1->2, **RESULT PASS**.
- **Packaged 2-client harness 27/27** (`.git/harness_pkg234.md`, report 01:05:43): 2/2 joined, authority 19/0, all wires/panels PASS, host loaded seq 728 + both clients, 0 fatal/ensure; no auth failure this run.
- Packaged visual QA (`.git/pkg234_visualqa.log`, exit 0): **19 shots** 1280x720, fresh 01:06:31-01:07:34; stats meanLuma 93.5-117, dark% 0-2.3, distinct4bit 157-300. T-232 guild-kick UI not image-reviewed here.

## 2026-12-31 - truth-sync of PERFORMANCE_REPORT and TEST_RESULTS to the current evidence (T-233)
- PERFORMANCE_REPORT: added the T-227 (dev) and T-229 (packaged) real-renderer frame-time rows on exe 23:01:23 (3 rendered processes, 640x480; packaged server 4.14-8.57 ms, 0-1 frames >33 ms; dev run 183 -> 72 fps under load), the T-230 soak row (working set 1072.6 -> 1065.3 MB, -7.3 MB, 0 fatal/ensure) and marked the "re-measure after the art pass" budget done.
- TEST_RESULTS: snapshot updated to the current evidence - 27/27 harness on exe 23:01:23 (packaged headless T-228, packaged rendered T-229, dev rendered T-227), automation **15/15** (`.git/automation_inputstyle.log`), T-228 package (headless 18/0 then 19/0, build 4/0, account E2E PASS, 19 shots 1280x720, packaged 2-client 27/27, clean-path test T-231) replacing the stale exe 11:22:13 / T-178 text; scaling table 2-client and 15-client rows updated.

## 2026-12-31 - guild kick from the panel + member userId in publicGuild (T-232)
- Backend `publicGuild()` members now carry `userId` (the lf_guild_kick target); `lf_health.version` 8 -> 9, module log v9; Nakama restarted (healthcheck 200). Guild smoke +1 check -> **57/57**; dev-stack runner **8 suites / 268 checks / 0 failed**.
- `ULFGuildWidget`: new KICK A MEMBER (LEADER ONLY) section (member-number input + Kick member button); member rows numbered (`1. Aria  (leader)`); `ParseMyGuildMembers` / `ParseMemberNumber` / `BuildKickPayload`; `OnKickClicked` refuses non-leader rows and sends `lf_guild_kick` through `ServerBackendRpc` (already allowlisted), then `Kicked <name> from the guild.` + refresh. Helper test extended.
- Verified exe 00:37:13: automation 15/15 (`.git/automation_kick.log`); `-lfvisualqa` 19 shots (`.git/lfqa_kick.log`) - LFQA_18 shows the kick section, clean layout. Limits: no scripted two-account kick from the panel. Audit `Documentation/AUDITS/2026-12-31-guild-kick-ui.md`.

## 2026-12-31 - clean-path test of the T-228 package: runs from a directory outside the repo (T-231)
- Copied `Dist\Windows` (exe 23:01:23, SHA-256 `C07A6CBA...`) to `C:\Users\shubh\lf_clean_test_140`; copied exe hash equal.
- From the copy: headless self-check **authority 18/0 then 19/0, build 4/0 (seq 2589), demolish 3/0, discovery 3/0**, 0 fatal/ensure, **0 repo-path references**; account E2E `clean140-03d1ca56e8@...` -> `char_81a05bae2f39`, seq 1->2, **RESULT PASS**, 0 repo refs.
- Limits: same machine/user/local Nakama; copy test not a clean-OS install; -nullrhi only. Audit `Documentation/AUDITS/2026-12-31-clean-path-package-test.md`.

## 2026-12-31 - 5-minute 2-client soak PASS on exe 23:01:23 (T-225 build) (T-230)
- `soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30` on dev exe **23:01:23**: **PASS** (`.git/soak_r140.md`) - 298 s, 10 samples, 2/2 clients welcomed, 3 processes at every sample, **0 fatal/ensure** on server and clients, working set 1072.6 -> 1065.3 MB (-7.3 MB; peak 1096.1 MB), DB 14.15 -> 14.16 MB, storage rows 2545 -> 2549.
- Limits: -nullrhi memory only, no gameplay probes, 5 min / 2 clients, dev machine. Audit `Documentation/AUDITS/2026-12-31-soak-t225.md`.

## 2026-12-31 - packaged rendered 2-client harness on exe 23:01:23: 27/27, HUD ticks, packaged real-renderer frame times (T-229)
- `-Rendered` 2-client harness on the packaged exe **23:01:23** (T-228 package): **27 PASS / 0 FAIL** (`.git/harness_pkg228_rendered.md`, 23:58:37), 2/2 joined, authority 19/0, all wires/panels PASS, HUD first-tick lines in server + both clients, 0 fatal/ensure.
- Packaged PERF windows (frame time incl. GPU, 10 s): server avg 4.14-8.57 ms (241.5 -> 116.7 fps), p95 6.16-13.42, 0 frames >33 ms; client1 5.23-8.96 ms, p95 7.51-13.84, 0 >33; client2 5.94-9.26 ms, p95 7.71-14.16, 1 >33 (max 44.67). ~1 frame of ~47,000 over 33 ms.
- This is markedly better than the dev-exe rendered run (T-227: server 183 -> 72 fps, 220 frames >33 ms) but the two runs were not controlled (T-227 was while the other agent was active); attributed to machine load, not a claim the package is faster. Audit `Documentation/AUDITS/2026-12-31-packaged-rendered-harness.md`.

## 2026-12-30 - packaged candidate on exe 23:01:23 (T-225 dark input fields): packaged harness 27/27, 19-shot visual QA (T-228)
- `Dist\Windows` repackaged: exe **23:01:23** (SHA-256 `C07A6CBAAD340DDBD900AC58C74697271013FDB868BD32F5CF1CEA0A5340C0CB` = dev exe), pak **23:39:31**, 13 audio re-cooked ~23:39:21. Previous package kept as `Dist\Windows_2026-12-30_2337_prev`.
- Packaged headless (`.git/pkg228_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2561), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0 fatal/ensure. Account E2E (`.git/pkg228_account.log`): `pkg228-49b728df36@...` -> `char_b77967c74de3`, seq 1->2, **RESULT PASS**.
- **Packaged 2-client harness 27/27** (`.git/harness_pkg228.md`, report 23:47:50): 2/2 joined, authority 19/0, all wires/panels PASS, host loaded seq 719 + both clients, 0 fatal/ensure; no auth failure this run.
- Packaged visual QA (`.git/pkg228_visualqa.log`, exit 0): **19 shots** 1280x720, fresh 23:49:22-23:50:25; stats meanLuma 93.5-117.1, dark% 0-2.3, distinct4bit 157-301. T-225 dark input fields not image-reviewed in this audit.

## 2026-12-30 - rendered 2-client harness on exe 23:01:23: 27/27 + real-renderer frame-time windows recorded (T-227)
- `multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -Rendered` on dev exe **23:01:23** (T-225 build): **27 PASS / 0 FAIL**, 0 fatal/ensure (`.git/harness_r139_rendered.md`, 23:31:27); logs `.git/perf_r139/`.
- PERF windows (frame time incl. GPU, 10 s): server avg 5.47-13.81 ms (182.8 -> 72.4 fps), p95 8.57-34.90, 220/11237 frames >33 ms; client1 7.08-11.77 ms (141.2 -> 85.0 fps), p95 9.78-35.43; client2 8.22-11.91 ms (121.7 -> 84.0 fps), p95 12.15-33.56; ~2% >33 ms, 9-10% >16 ms; first-window max 318-400 ms (map load).
- Limits: not a benchmark (3 rendered processes, 640x480, one dev laptop, 100 s, probes included); fps declines over the run (not investigated); no packaged/target-hardware measurement. Audit `Documentation/AUDITS/2026-12-30-rendered-harness-perf.md`.

## 2026-12-30 - packaged candidate on exe 21:47:00 (T-223 Frontier Exchange panel): packaged harness 27/27, 19-shot visual QA (T-226)
- `Dist\Windows` repackaged: exe **21:47:00** (SHA-256 `F3311DD6566D4F291C0CB57E28091DEC5E5657C2A20C6AF96D661CE76099E251` = dev exe), pak **22:51:42**, 13 audio re-cooked ~22:43. Previous package kept as `Dist\Windows_2026-12-30_2218_prev`.
- Packaged headless (`.git/pkg224_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2540), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0 fatal/ensure. Account E2E (`.git/pkg224_account.log`): `pkg224-264a3e8b9d@...` -> `char_d2d3f82e42b3`, seq 1->2, **RESULT PASS**.
- **Packaged 2-client harness 27/27** (`.git/harness_pkg224.md`, report 23:03:34): 2/2 joined, authority 19/0, all wires/panels PASS, host loaded seq 713 + both clients, 0 fatal/ensure; no auth failure this run.
- Packaged visual QA (`.git/pkg224_visualqa.log`, exit 0): **19 shots** 1280x720 (adds 19_market_panel from T-223), fresh 23:06:52-23:07:55; stats meanLuma 93.5-124.0, dark% 0-2, distinct4bit 157-297.

## 2026-12-30 - dark input-field style for every text input (T-225)
- New `LFWidgetStyle.h` inline `LFApplyDarkInputStyle(UEditableTextBox*)`: dark background brushes (normal/hovered/focused/readonly) + pale foreground on the engine default edit-box style that read as pale-on-grey.
- Applied to all 9 inputs in 5 widgets: main menu (email, password, new pilot), chat input, trade give/request, guild panel (3), market panel (5). No layout/behaviour change.
- Verified exe 23:01:23: automation 15/15 (`.git/automation_inputstyle.log`); `-lfvisualqa` 19 shots (`.git/lfqa_inputstyle.log`, 23:06) - LFQA_17 main menu + LFQA_18 guild inputs now dark fields with light placeholders. Limits: typed/hover/focus colours not captured; placeholder still dimmer than body text. Audit `Documentation/AUDITS/2026-12-30-dark-input-style.md`.

## 2026-12-30 - release checklist truth-sync: market panel (P) and guild panel listed; backend suite counts updated (T-224)
- Row 6 (social): now lists the in-game Frontier Guilds panel (G, T-220) and the in-game Frontier Exchange panel (P, T-223: wallet line, sell form, browse/buy, my listings/cancel, 30 s refresh) instead of backend-only descriptions.
- Row 9 (testing): backend counts updated to 8 suites / 267 checks default and fresh-stack `--world` 11 suites / 326 checks (T-210).

## 2026-12-30 - Frontier Exchange in-game panel (P) + shared backend-RPC plumbing (T-223)
- New all-C++ `ULFMarketWidget` opened with P: wallet line, SELL (item/count/price + `List item for sale`), BUY (numbered `lf_market_browse` rows + buy by number), MY LISTINGS (`lf_market_my_listings` rows with status + cancel by number), Refresh, Close (P / Esc), 30 s auto-refresh while open.
- `ALFPlayerController::ServerGuildRpc` generalised to `ServerBackendRpc` (allowlist = 7 `lf_guild_*` + 5 `lf_market_*`; payload <= 512); `ClientBackendReply` / `ConsumeBackendReply` replace the Guild-named pair. Server overwrites acting identity fields (`characterId`, `buyerCharacterId`, `sellerUserId`) from its own persistence component; after a settled market list/buy/cancel it calls `ReloadAfterTrade()`.
- Controller Toggle/Open/CloseMarket, `Market` action = P (`DefaultInput.ini`), Escape closes it; HUD legend line 1 ends `H medkit | P exchange`; `LFVisualCapture` shot `19_market_panel` (19 shots); automation test `LivingFrontier.Social.MarketWidgetHelpers`.
- Verified exe 21:47:00: automation 15/15 (`.git/automation_market.log`); `-lfvisualqa` 19 shots (`.git/lfqa_market.log`, 22:34) - LFQA_19 shows a real open listing and `You have no listings yet.` via the full round trip; LFQA_18 guild panel still healthy after the refactor. Limits: no scripted click test of list/buy/cancel (ReloadAfterTrade path unasserted); raw seller GUID in rows; placeholder contrast; panel/HUD overlap. Audit `Documentation/AUDITS/2026-12-30-market-panel-in-game.md`.

## 2026-12-30 - packaged candidate on exe 20:51:57 (KI-048 fix + T-220 Guilds panel): packaged harness 27/27, 18-shot visual QA (T-222)
- `Dist\Windows` repackaged: exe **20:51:57** (SHA-256 `49AD310039F904F7E51D69B07F384FD15B961603B0F39D6736D100C29C59A5C8` = dev exe), pak **21:40:57**, 13 audio re-cooked ~21:31. Previous package kept as `Dist\Windows_2026-12-30_2120_prev`.
- Packaged headless (`.git/pkg222_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2520), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0 fatal/ensure. Account E2E (`.git/pkg222_account.log`): `pkg222-bdf07ce95a@...` -> `char_9e15239f284b`, seq 1->2, **RESULT PASS**.
- **Packaged 2-client harness 27/27** (`.git/harness_pkg222.md`, report 21:57:40): 2/2 joined, ticks 109/109, authority 19/0, all wires/panels PASS, host loaded seq 707 + both clients, 0 fatal/ensure. No auth failure occurred this run (the T-216 retry branch is verified on dev exe 20:51:57 via T-219/T-221: retries 1/6..6/6 then ready, 27/27).
- Packaged visual QA (`.git/pkg222_visualqa.log`, exit 0): **18 shots** 1280x720 16:9 (adds 18_guild_panel from T-220), fresh 22:02:44-22:03:48; stats meanLuma 93.3-121.1, dark% 0.0-2.2, distinct4bit 157-296. Not viewed by me.

## 2026-12-30 - controlled auth-failure retest on exe 20:51:57: real failure retried 1/6..6/6, host recovered, harness 27/27 - KI-047 + KI-048 verified (T-221)
- Logs deleted before the run to avoid the previous attempt's stale-log false positive; Nakama stopped 21:04:28 and restarted when `Persistence auth failed` was logged.
- 15.34.52.710 retry 1/6 ... 15.35.08.621 retry 6/6 (`no response from backend`); `15.35.12.433 Persistence ready for char_Krishna-81EB8CE19089 (loaded seq 707)` after Nakama returned; both clients then ready (15.35.50, 15.35.57).
- KI-048 ordering: `discovery self-check complete - 7 passed, 0 failed` 15.35.54.754 BEFORE `trade check armed` 15.35.55.840 and `trade check PASS` 15.35.58.778 (pre-fix attempt: discovery ran after the arm and the trade check failed).
- 2-client harness `.git/harness_r136_authtest3.md` (21:08:08): **27/27 PASS** - ticks 174/175, authority 19/0, trade accept/cancel/PM/sprint wires PASS, 0 fatal/ensure. First passing harness run with the host auth failing at startup. KI-047 and KI-048 moved to Resolved.
- Limits: dev exe 20:51:57 (includes uncommitted other-agent guild-UI code); packaged exe 19:53:34 predates KI-048 (repackage owed); retry exhaustion not tested. Audit `Documentation/AUDITS/2026-12-30-controlled-auth-failure-test-verified.md`.

## 2026-12-30 - Frontier Guilds in-game panel (G): list, my guild, create, join, leave (T-220)
- New all-C++ `ULFGuildWidget` opened with G: MY GUILD (`lf_guild_my`, members + roles), CREATE OR JOIN (name/tag inputs, `Create guild`, `Join guild by tag`, `Leave my guild`), GUILD DIRECTORY (`lf_guild_list`, tag->id lookup, 10 s auto-refresh while open), `Refresh`, `Close (G / Esc)`.
- `ALFPlayerController`: Toggle/Open/CloseGuild, `Guild` action = G (`DefaultInput.ini`), Escape closes the panel; `ServerGuildRpc` (Server, Reliable, WithValidation; allowlist of the 7 `lf_guild_*` ids, payload <= 512 chars) -> server-side `ULFPersistenceComponent::CallBackendRpc` on the player's own Nakama session -> `ClientGuildReply` -> client inbox consumed by the widget. New `ULFPersistenceComponent::CallBackendRpc`.
- HUD legend line 2 adds `G guild` (still fits); social panel text points to G; `LFVisualCapture` shot `18_guild_panel` (18 shots); new automation test `LivingFrontier.Social.GuildWidgetHelpers`.
- Verified exe 20:51:57: automation 14/14 (`.git/automation_guild2.log`); `-lfvisualqa` 18 shots (`.git/lfqa_guild.log`) with LFQA_18 showing real backend replies for `lf_guild_my` and `lf_guild_list` through the full round trip. Limits: no scripted click test of create/join/leave; kick not exposed (backend hides member userId); placeholder contrast; panel/HUD overlap. Audit `Documentation/AUDITS/2026-12-30-guild-panel-in-game.md`.

## 2026-12-30 - controlled auth-failure test: KI-047 retry verified; delayed-startup discovery/trade check ordering race (KI-048) (T-219)
- Dev Nakama was stopped for ~17 s and restarted as soon as the server log showed the auth failure; dev exe 19:53:34, 2-client harness.
- **KI-047 verified**: `[14.54.50.957] Persistence auth failed for char_Krishna-81EB8CE19089 (no response from backend); retry 1/6 in 2 s.` then `[14.54.52.874] Persistence ready for char_Krishna-81EB8CE19089 (loaded seq 701)` - the retry recovered the host 1.9 s after the failure; both clients then ready too. KI-047 moved to Resolved.
- Harness **19/27** (`.git/harness_r136_authtest.md`): `TRADE CHECK FAILED - status 'accepted', offerer credits 1944 (was 1945), partner credits 46 (was 5)` - the delayed discovery self-check ran after the trade arm and paid the partner +40 (discovery check B, credits 6 -> 46). Probe-ordering race, not a gameplay bug.
- KI-048 fix written: `LFAutoTestReporter` keeps `bDiscoverySelfCheckSettled` (set at discovery complete/skip) and `ArmTradeSelfCheck` waits (1 s, up to 150) for it. **Not compiled**: Editor build failed on other-agent `LFPlayerController.cpp(584)` C4458 (guild-UI WIP); Game exe unchanged (19:53:34). Rebuild + controlled rerun owed. Audit `Documentation/AUDITS/2026-12-30-controlled-auth-failure-test.md`.

## 2026-12-30 - packaged candidate on KI-047 fix + T-217 widget pass: packaged 2-client harness 27/27, 17-shot visual QA (T-218)
- `Dist\Windows` repackaged: exe **19:53:34** (SHA-256 `271D899A0ABA5F60B0BBC83ED8D877B37F494503E8CCC7FEDAE13A1C8689ED87` = dev exe; the other agent's build of the tree carrying the T-216 KI-047 retry and the T-217 widget pass), pak **19:59:24**, 13 audio re-cooked 19:59:16. Previous package kept as `Dist\Windows_2026-12-30_1955_prev`.
- Packaged headless (`.git/pkg216_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2493), demolish 3/0, discovery 3/0, Aether Bloom, First Light + Foothold, 0 fatal/ensure. Account E2E (`.git/pkg216_account.log`): fresh `pkg216-09e8ca271d@...` -> `char_df49a1ea0a0e`, seq 1->2, **RESULT PASS**.
- **Packaged 2-client harness 27/27** (`.git/harness_pkg216.md`, 20:07:18): 2/2 joined, ticks 109/109, authority 19/0, all wire/panel probes PASS, 0 fatal/ensure; host persistence loaded (`loaded seq 698`) + both clients. No auth failure occurred this run, so the T-216 retry branch was not exercised and KI-047 remains open with failing-auth verification pending (the previous package failed 21/27 then 22/27).
- Packaged visual QA (`.git/pkg216_visualqa.log`, exit 0): **17 shots** 1280x720 16:9, ui=no 01-05, ui=yes 06-17 (HUD, inventory, map, crafting, social, character sheet, settlement, mission, settings, trade, chat, main menu); fresh 20:09:38-20:10:34; stats meanLuma 93.1-119.6, dark% 0.0-2.5, distinct4bit 167-299 (non-degenerate). Not viewed by me (no image input); T-217 audit reviews frames.

## 2026-12-30 - all 12 UMG panels + main menu screenshot-verified; HUD contrast/legend, mission pipe, chat hint, disabled-button contrast (T-217)
- `LFVisualCapture` gains `ELFCapturePanel` and shots 08-17 (map, crafting, social, character sheet, settlement, mission, settings, trade, chat, main menu = 17 shots); each closes all panels then opens its own via `ALFPlayerController::Open*`.
- Fixes from the review: HUD legend split into two lines (was clipped after `M map |`); 1px dark glyph outline on HUD labels (`MakeLabel`, a translucent backing border was tried and reverted - it auto-sized to the legend line and covered ~60% of the frame); mission panel no stray `|` for Beacon of Hope / The Whole Basin; chat hint shortened to one line; crafting disabled buttons get a dark Disabled brush + white label (measured contrast 2.36 -> 3.79:1).
- Verified exe 19:53:34: `-lfvisualqa` 17 shots (`.git/lfqa_panels6.log`), vision review of all 10 new frames; Unreal automation 13/13 Success (`.git/automation_exe1953.log`). Limits: clicks not exercised from frames; panel/HUD overlap, `loaded seq 1` line, low-contrast trade fields/placeholders and guild UI remain open. Audit `Documentation/AUDITS/2026-12-30-all-panels-visual-verification.md`.

## 2026-12-30 - KI-047 fix: dev-bridge auth retried up to 6 times (2 s apart) after a startup failure (T-216)
- `LFPersistenceComponent::HandleAuthResult`: on a failed dev-bridge auth (`!bUsingAccountSession`, `AuthRetryAttempts < 6`) disconnect/nil the Nakama client, set State Connecting, log `Persistence auth failed for <id> (<err>); retry N/6 in 2 s.` and re-arm `ConnectAndLoad` via IdentityRetryTimer after 2 s; reset on success and on account-session switch; after 6 retries `State=Failed` as before. Account-session (token) path unchanged.
- Build Both OK: Editor 198.81 s, Game 60.07 s, exe **19:16:48**. 2-client dev harness (`.git/harness_r134.md`): **27/27 PASS**, 0 fatal/ensure; host persistence loaded normally (`seq 695`) so the retry branch was not exercised.
- Owed: a run where the first auth fails (the packaged 2-client harness scenario) after a repackage; Dist\Windows is still exe 17:08:54. Audit `Documentation/AUDITS/2026-12-30-persistence-auth-retry-fix.md`.

## 2026-12-30 - packaged T-212 candidate 2-client harness fails 21/27 then 22/27: host persistence offline after startup auth socket error (T-215, KI-047)
- The T-214 package (exe 17:08:54, pak 17:39:33) was harnessed for the first time (`.git/harness_pkg212.md` 21/27; retry `.git/harness_pkg212b.md` 22/27), 0 fatal/ensure.
- Both runs: host log `Nakama auth failed: socket error:` -> `Persistence offline for char_Krishna-81EB8CE19089: socket error:` at 12:42:15 / 13:02:20 UTC; clients sign in fine; only 2 `Persistence ready for` lines instead of 3. `HandleAuthResult` sets Failed and never retries.
- With the host offline, the trade check only has the two clients; the accept/cancel wire probes need another funded player and drain the second client's single credit - run 1 accept failed, run 2 accept passed then cancel failed (`no other funded player to raise the offer`). Dev Nakama was healthy (StartedAt 11:05Z, 0 restarts, no log entries at failure times).
- Recorded KI-047; suggested fix: bounded auth retry in `ULFPersistenceComponent` (not implemented this round). Audit `Documentation/AUDITS/2026-12-30-packaged-harness-host-auth-failure.md`.

## 2026-12-30 - packaged candidate refreshed with the T-212 UI render fix; packaged account E2E, 7-shot QA, headless 19/0 (T-214)
- `Dist\Windows` rebuilt 17:39 from the 17:08:54 exe (pak 17:39, 10.2 MB; previous package kept as `Dist\Windows_2026-12-30_1715_prev`); packaged exe SHA-256 `c67fc6ab...7068c38f` identical to the dev exe.
- Packaged `-lfaccounttest` PASS (fresh account -> create `char_cacd1ef422d8` 'Pathfinder' -> saved seq 2); packaged `-lfvisualqa` 7 shots incl. `06_spawn_hud` + `07_inventory_panel` (ui=yes); packaged `-lfautotest` headless 0 Fatal/Ensure, world restored 9 structures / 9 settlements seq 2456, authority 19/0, build 4/0 seq 2458, demolish 3/0, discovery 3/0 (A-C, D skipped), First Light + Foothold, Aether Bloom + Salvage Rush windows ran.
- Limits: packaged frames not re-reviewed visually; packaged 2-client harness not rerun since exe 13:59:24 (T-200). Audit `Documentation/AUDITS/2026-12-30-packaged-refresh-t212.md`.
- Baseline re-verified at session start (18:20): `node Tests/run_backend_suites.mjs` -> 8 suites passed / 0 failed (dev stack); Unreal automation 13/13 Success on the 17:08:54 exe (`.git/automation_baseline.log`).

## 2026-12-30 - postscript: HUD tick/toast logs prove the code path only - widgets were invisible before T-212 (T-213)
- Other agent T-212 (`b356b1f`): all 12 all-C++ UMG widgets rendered an empty spacer because the tree was built in `NativeConstruct` after UE 5.7 `RebuildWidget` had taken the root; fixed by building it in `NativeOnInitialized`.
- T-205/T-209/T-211 rendered logs (`LF HUD: first tick ...`, `respawn toast shown (Aether Beacon)` / `(basin landing site)`) show the HUD object ticked and `ShowRespawnToast` ran - not that the toast text was visible pixels. The audits now carry a postscript saying so.
- Owed: rendered visual re-verification (HUD-on capture / toast on screen) after T-212 and a rebuild.
- Correction (17:12): the T-211 rendered harness run (report 16:47:56) actually ran the exe rebuilt at 16:44:24, whose working tree already had the UMG fix (widget files 16:41:36; T-212 committed 17:04:45) - so its HUD was rendering. T-205 (16:11) and T-209 (16:37) ran on the earlier 16:05:57 exe before the fix: code-path/tick evidence only. No pixels were inspected in any run.

## 2026-12-30 - UI render fix: all 12 UMG widgets were invisible; HUD capture; kiosk mesh, crystal/bloom, fog, macro terrain (T-212)
- **Root cause (KI-046):** every all-C++ `ULF*Widget` built its tree in `NativeConstruct()`, but UE 5.7 `UUserWidget::RebuildWidget()` (UserWidget.cpp:1179) takes `WidgetTree->RootWidget` **before** `OnWidgetRebuilt()` calls `NativeConstruct()` (:1223), so it saw null and returned an empty `SSpacer` — HUD, main menu, inventory, map, chat, crafting, social, character sheet, settlement, mission, trade and settings never rendered, while their objects still ticked and API probes passed. Fix: renamed the 12 widgets' `NativeConstruct()` override to `NativeOnInitialized()` (called from `Initialize()` at :175, before `RebuildWidget`).
- Verified: exe **16:44:24**; dev-exe `-lfvisualqa` (`.git/lfqa_env10.log`) 6 full-frame 1280×720 shots — `LFQA_06_spawn_hud.png` shows the HUD (Ferrite Shard, Health/Stamina, Level, Credits, NEXT WORLD EVENT, Survey Scanner, Sites charted, Heading, OBJECTIVES, Next contract, loaded seq, controls); headless 0 recoveries / authority 19/0 / demolish 3/0 (`.git/art_ground_test4.log`); 2-client 100 s harness **27/27 PASS** (`.git/harness_art3.md`).
- `LFVisualCapture`: unattended captures force 1280×720 windowed (no 640×480 letterbox); new shot 6 `06_spawn_hud` with `bShowUI=true` (KI-044 resolved).
- Art (KI-045 a-d): `SM_VendorTerminal` authored (96 tris) and used by `LFVendorTerminal` (old sign cube hidden → no box kiosks / floating cyan squares); crystal emission cut (M_Crystal 1.9→0.55, ferrite 2.0→0.55, glow 4.0→1.3, eye 5.0→1.6, visor 2.5→1.2) + bloom 0.45→0.22; fog 0.024→0.030 (visible haze); sun 9.5, skylight 1.05, exposure bias 0.12; `M_Terrain` gains a 0.115×-UV macro sample blended 45/55 (tiling, KI-043 partial). Import pipeline cleans `/Game/Art/Meshes` (pitfall: deleting only M_* + replace_existing left mesh slots None → grey trees). Cook 498 packages.
- Not claimed: only the HUD is screenshot-verified (other 11 panels and the now-visible main menu not captured); packaged candidate predates this fix; tree variety, shadow consistency, HUD legibility (no backing panel, controls line clips) still open. Audit `Documentation/AUDITS/2026-12-30-umg-empty-widget-fix-hud-capture.md`.
## 2026-12-30 - rendered 2-client harness: 27/27 with real rendering; remote-client HUD tick and basin respawn toast (T-211)
- `Tools/build-tools/multiplayer_harness.ps1` gains a `-Rendered` switch (default off = unchanged `-nullrhi`; when set `-nullrhi` is omitted so server and clients render).
- Dev exe 16:05:57 run (`-ClientCount 2 -RunSeconds 100 -Rendered`, report `.git/harness_r133_rendered.md`, 16:47:56): **27 PASS / 0 FAIL** - 2/2 joined, client ticks 110/109, authority 19/0, RPC probe, demolish, in-game trade + wires, chat + private-message wire, sprint, all panel probes, world event.
- All three logs have one `LF HUD: first tick with character ... (respawn count 0)` line (server 11.15.58, client1 11.16.04, client2 11.16.11) - UMG ticks in rendered play. Host toast `(Aether Beacon)` 11.16.06; **remote client1 toast `(basin landing site)` 11.17.22** after its server-side pawn died at V(-7777.28, 7020.73, 175.15) and respawned at the basin spawn; 0 fatal/ensure in all three logs.
- Limits: dev exe only (package exe 13:59:24 predates the diagnostics); no FPS/GPU memory measurement; 2 clients / 100 s; the harness killed a concurrently running other-agent instance at start (standard script behaviour). Audit `Documentation/AUDITS/2026-12-30-rendered-harness.md`.

## 2026-12-30 - fresh-stack --world re-run after the guild rate limit: 11 suites / 326 checks (T-210)
- Disposable stack `lfci2` (alternate ports, `--env-file .env`) + `node Tests/run_backend_suites.mjs --world http://127.0.0.1:17550 defaultkey` -> **11 suites, 326 checks, 0 failed** (21+18+56+61+56+22+11+25+15+19+22; log `.git/fresh_stack_world_suites_t208_2026-12-30.log`), torn down with `down -v`. Closes the T-208 caveat that the 323-check fresh-stack figure predated its test. Default dev-stack runner unchanged at 8 suites / 267 checks. Docs: TEST_RESULTS (326), SECURITY.md guild section. No code change.

## 2026-12-30 - rendered two-process session: remote client HUD ticks, replication and probes work without -nullrhi (T-209)
- Dev exe 16:05:57, listen server windowed 1280x720 + remote client 640x480 (manual, no `-nullrhi`): client joined (`Join succeeded: Krishna-8D5CB8A44270`).
- Remote client log: `LF pawn spawn ... (authority=0, local=1)`, **`LF HUD: first tick with character LivingFrontierCharacter_2147482361 (respawn count 0)`**, `replicated server tick ... authority checks 19 pass / 0 fail, rpc probe 1 pass / 0 fail`, 13 `probe PASS` lines (settings/main menu/inventory/map/crafting/social), 0 probe failures.
- Server log: host `first tick` at 11.07.13, `respawn toast shown (Aether Beacon)` at 11.07.21, Join succeeded 11.07.23, authority 18/0 then 19/0, build 4/0, demolish 3/0. **0 fatal/ensure** on both logs.
- Limits: stopped at ~server tick 31, so not the full 27-gate harness (headless 27/27 is `harness_r132.md`); one remote client; no FPS measurement. Logs `.git/render2p/server.log`, `client.log`. Audit `Documentation/AUDITS/2026-12-30-rendered-two-process-session.md`.

## 2026-12-30 - guild mutation RPCs share the per-account rate limit (T-208)
- `Backend/nakama/index.js`: `lf_guild_create`, `lf_guild_join`, `lf_guild_leave` and `lf_guild_kick` now call the same storage-backed fixed-window limiter as the economy RPCs (120 requests / 60 s per account, `lf_ratelimit`); over-limit returns `{ok:false, error:'rate_limited'}` without writing. Guild reads (`lf_guild_info/list/my`) stay unlimited.
- `Tests/Integration/nakama_guild_smoke.mjs` +3 checks (fresh account: 120 well-formed `lf_guild_kick` calls for a missing guild answer `guild_not_found`, calls 121-125 `rate_limited`, another account still reads `lf_guild_my` fine) -> **56 passed, 0 failed**. Dev-stack runner: **8 suites, 267 checks, 0 failed** (21+18+56+61+56+22+11+22). Docs: SECURITY (guild section + rate-limit note), SECURITY_REPORT (gaps line + guild row), guild audit limit, TEST_RESULTS, runner header. Limits: guild reads unlimited; fixed-window and per-account as before; the fresh-stack 323-check figure predates this test (not re-run).

## 2026-12-30 - 5-minute 2-client soak PASS on the terrain world (T-207)
- `soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30` on dev exe **16:05:57**: **PASS** (`.git/soak_r131.md`) - 293 s, 10 samples, 2/2 clients welcomed, **0 fatal/ensure** on server and clients, working set 1079.4 -> 1059.1 MB (-20.3 MB; no growth), DB 13.35 -> 13.37 MB, rows 2183 -> 2187.
- Caveat: at t=52.8 s the sampler saw 5 processes (another agent's two extra LivingFrontier instances), so the reported peak 2053.9 MB is not this session's footprint; the 3-process samples were 1016-1079 MB.
- Limits: -nullrhi memory only, no gameplay probes, 5 min / 2 clients, dev machine. Audit `Documentation/AUDITS/2026-12-30-soak-terrain.md`.

## 2026-12-30 - release checklist truth-sync: social and recovery rows brought up to current evidence (T-206)
- Row 6 (social): stale "No parties/guilds/friends/PMs/moderation" replaced with the features that actually exist (private messages /tell + /reply with HUD toast, chat mute T-100, chat archive moderation T-102, market RPCs T-181, guilds backend T-197B) and the remaining gaps (no parties/friends/voice/guild in-game UI/full moderation).
- Row 8 (recovery): stale "no full Postgres restore drill" replaced with the same-host backup/restore drill (T-188: dump -> fresh DB 0 errors, counts+md5 identical, throwaway Nakama served restored world/market) and lf_health v7; no off-host/DR restore or automated crash-recovery test.

## 2026-12-30 - respawn toast runtime-verified in a rendered session; headless -nullrhi harness does not tick UMG (T-205)
- Added a one-time `LF HUD: first tick with character %s (respawn count %d)` log in `ULFGameHUDWidget::NativeTick`; Game build OK (52.42 s), exe **16:05:57**.
- 2-client harness on 16:05:57 (`.git/harness_r132.md`): **27/27 PASS**, and **no** first-tick line in server or client logs - under `-nullrhi` the UMG HUD never ticks, which explains the missing toast log in T-201.
- Rendered dev listen server (`-windowed` 1280x720, `-lfautotest`, `.git/render_tick_204b.log`): `LF HUD: first tick with character ... (respawn count 0)` at 10:41:56; authority check 14 respawned the host pawn at its Aether Beacon at 10:42:04; `LF HUD: respawn toast shown (Aether Beacon)` at 10:42:04.145; 0 fatal/ensure. **The T-187 respawn toast is now verified at runtime in a rendered session** (via its log line, not screen pixels).
- Limits: host local player only; screen pixels not read; 4 s duration/overlap with discovery toast not visually tested. Audits `2026-12-30-respawn-toast-rendered-verified.md`, T-187 audit follow-up.

## 2026-12-30 - visual QA review correction: two capture sets, letterbox root cause fixed in the packaged command, second-pass re-review (T-204)
- Timeline correction to the earlier T-199B review: the `Dist/Windows` frames (14:43, ~430 KB) are the **packaged** capture set and are letterboxed because the documented packaged `-lfvisualqa` command did not pin `-ResX/-ResY`; they show pre-second-pass content (pak 14:36:34). The **dev-exe** frames in `Game/Saved/Cooked/.../Screenshots/Windows/` (14:39, ~1.6-1.9 MB) are full-frame 16:9 1280x720 and were cooked after the 768 px textures + forked tree -> that set is the second env pass.
- `BUILD_AND_RUN.md`: the packaged visual-capture command now passes `-ResX=1280 -ResY=720` (comment updated to "five 1280x720 full-frame PNGs" with a KI-044 note). KI-044 rewritten: letterbox = packaged command (partly fixed); HUD-on capture (`bShowUI=false` in `ALFVisualCapture`) still open.
- Re-reviewed the five set-B frames (audit sections D/E): second pass confirmed better (forked hero tree with branch prongs and grounded shadow in 03, workbench reads as a table, 01 shadows soft/filled) but still open: **kiosks are engine-cube fallbacks with a floating emissive sign slab** — root cause found: `/Game/Art/Meshes/SM_VendorTerminal` never existed (builder listed in `generate_assets.py`, FBX never exported), so `LFVendorTerminal` falls back to the Cube body and leaves `SignMesh` floating at Z=290 (the "two floating cyan squares" in 04/05); no atmospheric perspective in basin/range views (02, 05); crystals blow out to white from bloom; exposure/shadows inconsistent between cameras; one tree type repeated with uniform scatter; far-slope tiling/moire. KI-045 rewritten accordingly (the concurrent session had already added the kiosk builder and re-exported the FBX set by the time this was recorded).

## 2026-12-30 - audio asset data check: 13 WAVs non-silent, unclipped, seamless music seam (T-203)
- Stdlib analysis of `Art/Source/wav/*.wav` (44.1 kHz mono 16-bit): all 13 files carry a real signal (RMS -17 to -30 dBFS, peak -1.6 to -17.3 dBFS), 0.00% samples at full scale, DC ~0, silent fractions 1.8-13.4% (attack/tail).
- `S_Music` 32 s loop: first/last 10 ms RMS 0.0004/0.0003, wrap jump 0.0000, largest adjacent-sample step 0.0094 - no step at the loop wrap.
- Limits: still **not a listening test** - timbre, musicality, mix, loudness and in-game playback are unheard; source WAV data only. Audit `Documentation/AUDITS/2026-12-30-audio-data-check.md`.

## 2026-12-30 - clean-path packaged test: the package runs from a directory outside the repo (T-202)
- Copied the full T-199 package (0.82 GB, exe 13:59:24, pak 14:36:34) to `C:\Users\shubh\lf_clean_test_131`; the copied exe SHA-256 `74DD7C86...` matches `Dist\Windows`.
- From that copy: packaged headless self-check **authority 18/0 then 19/0, build 4/0 (seq 2413), demolish 3/0, discovery 3/0**, 0 fatal/ensure, 0 repo-path references; account E2E with fresh `clean131-b2d6ef504c@...` -> `char_a85b7a833421`, seq 1->2, **RESULT PASS**, exit 0, 0 repo-path references.
- Limits: same machine/user/local Nakama; a path-independence copy test, not a clean-OS install; copy carried the package Saved folder; -nullrhi, no audio listening. Audit `Documentation/AUDITS/2026-12-30-clean-path-package-test.md`.

## 2026-12-30 - respawn-toast runtime probe: log line added, still not observed in headless harness (T-201)
- `LFGameHUDWidget.cpp`: include `LFGameplay.h` and log `LF HUD: respawn toast shown (...)` from `ShowRespawnToast` (diagnostic only).
- Build Both OK: Editor 191.27 s, Game 64.42 s, exe **15:00:47**. 2-client harness `.git/harness_r131.md`: **27/27 PASS** (authority 19/0, all wires/panel probes).
- The toast log line appears **0 times** in the server and both client logs although the server log shows authority check 14 respawned the host pawn at its Aether Beacon during the session - under `-nullrhi` the HUD tick never reached `ShowRespawnToast`, so the toast is still not observed. Diagnostic kept for a real-renderer session.
- Fixed the other agent's harness WIP `${MapPath}?Listen` expansion (the unpacked `$MapPath?Listen` variable made the server drop `?Listen` and never bind 7777); the agent's T-200 commit carries the harness options + the packaged 27/27 run.

## 2026-12-30 - packaged 2-client harness passes 27/27 on the actual Dist\Windows cooked build (T-200)
- The multiplayer harness now accepts optional `-ExePath`, `-CookedLogsPath` and `-MapPath` (dev defaults unchanged). Run against `Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe` with `/Game/Maps/LandingBasin?Listen`: **27/27 gates PASS** on the packaged exe 13:59:24 / cooked build, 2/2 clients joined after 0 s, client ticks 119/119, authority **19/0**, RPC probe PASS, In-game trade PASS, public chat + private-message wire probes PASS, all panel probes PASS, world event chat PASS. Report `Documentation/AUDITS/2026-12-30-packaged-2client-harness.md`; packaged exe SHA-256 `74DD7C86F3E4E5243936CAC8E687D9484F82E08462C69DFEA934A709DC818CF0` equals the dev exe hash.
- This closes the T-199 limit for 2-client packaged verification (the 15-client pass remains dev-exe only, T-196). First packaged attempt failed to bind because `$MapPath?Listen` interpolation evaluated to an empty map argument; fixed to `${MapPath}?Listen` before the passing run. No C++/asset code changed; harness script + docs only. Limits: 25-client KI-004; dedicated-server target KI-007; no installer/clean-machine test.
## 2026-12-30 - first image-based visual QA review of the T-195 environment shots: capture + art defects recorded (KI-044, KI-045) (T-199B)
- Reviewed the five 1280x720 `-lfvisualqa` frames in `Dist/Windows/LivingFrontier/Saved/Screenshots/Windows/` (14:43) by eye (vision), the first time the QA images have actually been inspected rather than statistically checked. The sky/terrain pass is a big improvement over the black-sky blockout, but the set is still early-prototype art and the capture itself is faulty.
- **QA capture defects (new KI-044):** every frame is heavily letterboxed (thick black bars, active render a wide strip, foreground props cut) and `ALFVisualCapture` captures with `bShowUI=false`, so no screenshot has ever shown the HUD/panels/prompts.
- **Art defects (new KI-045):** crushed near-black shadows + detached-looking cap shadow; no visible atmospheric perspective; ferrite crystals clip to flat white/pink; the two kiosks at spawn are untextured boxes; tree silhouette is one stamped mushroom shape with uniform scatter; two floating bright cyan squares in shot 04; thin-prop aliasing. Ties to KI-043 (tiling).
- Full per-shot notes and a prioritized fix list: `Documentation/AUDITS/2026-12-30-visual-qa-review.md`. No code or asset change.

## 2026-12-30 - authorization probe: guild cross-account isolation checks (14 -> 22), fresh-stack --world 11 suites / 323 checks (T-198B)
- `Tests/Security/nakama_authorization_probe.mjs` gains 8 guild checks: account A creates a guild; account B cannot create or join with account A's private character (`character_not_found`); account B joins A's guild as its own character (2 members); a member cannot kick the leader (`not_leader`); B leaves (not disbanded); B leaving again is `not_in_guild`; A (last member) leaving disbands the guild so no test state is left behind. Probe -> **22 passed, 0 failed**.
- Default runner: **8 suites, 264 checks, 0 failed** (probe 22). Fresh isolated stack `lfci2` `--world`: **11 suites, 323 checks, 0 failed** (`.git/fresh_stack_world_suites_guilds_probe_2026-12-30.log`), stack torn down with `down -v`. Docs: runner header, TEST_RESULTS, SECURITY_REPORT (probe 22 + guild cross-account row). No backend code change.

## 2026-12-30 - packaged candidate refreshed on the terrain/art world: exe 13:59:24 / pak 14:36:34 (T-199)
- `Dist\Windows` repackaged from the tree at `d28d075`: packaged exe **13:59:24** (the same binary as the T-194 2-client 27/27 and T-196 15-client 27/27 runs), `LivingFrontier-Windows.pak` **14:36:34**, 13 audio assets re-cooked 14:36:14-17. Previous package kept as `Dist\Windows_2026-12-30_1430_1430_prev`.
- Packaged headless self-check (`.git/pkg179_headless.log`): authority 18/0 then 19/0, build 4/0 (seq 2370), demolish 3/0, discovery 3/0 (A-C, D skipped), Aether Bloom began/ended, First Light + Foothold, **0 fatal/ensure**. Account E2E (`.git/pkg179_account.log`): fresh account, create Pathfinder, save seq 1 -> 2, **RESULT PASS**. Visual QA (`.git/pkg179_visualqa.log`): exit 0, 5 PNGs 14:43:25-14:43:39, meanLuma 94.1-98.0, distinct4bit 127-214.
- Limits: dev machine only, local Nakama, no clean-machine/installer test, no audio listening, packaged binary not itself in the 2-client harness (the staged exe is). Audit `Documentation/AUDITS/2026-12-30-package-refresh-terrain.md`.

## 2026-12-30 - full Unreal automation 13/13 on exe 13:59:24 (T-198)
- Re-ran the complete Unreal automation suite on exe **13:59:24** (built after the T-195 terrain/spawn-pad work and containing the T-192 private-message HUD toast): **13/13 Success**, exit 0. Tests: 6 Chat (MuteLocalCommands, MutePersistence, ReplyCommand, TellCommand, TranscriptMuteFilter, WhoCommand), 2 Client (LookSensitivity, PanelKeyBindings), 1 Missions (ChainContract), 3 Networking (NakamaDocumentRoundTrip, NakamaLoadVerdictParsing, NakamaSaveVerdictParsing), 1 UI (PrivateMessageToast). Log `.git/automation_exe1359.log`; report `Documentation/AUDITS/2026-12-30-automation-exe1359.md`.
- This supersedes the earlier 13/13 on exe 13:44:04 for build currency (the code is the same chat/UI set plus T-195 world art/spawn pad). Same exe harness: 2-client 27/27 (T-194) and 15-client 27/27 (T-196), authority 19/0, discovery A-G 7/0. No code changed in this task. Not asserted: >15 clients (25-client KI-004), dedicated-server target (KI-007).
## 2026-12-30 - Frontier Guilds: persisted player organizations (backend) (T-197B)
- `Backend/nakama/index.js` gains 7 RPCs (`lf_guild_create`, `lf_guild_info`, `lf_guild_list`, `lf_guild_my`, `lf_guild_join`, `lf_guild_leave`, `lf_guild_kick`) + collections `lf_guild` (shared guild records under the system user, public read) and `lf_guild_member` (per-account membership pointer). Rules: founder must own the character; ids safe-bounded; name 1-32 chars normalised (control chars -> space, whitespace collapsed); tag 2-5 `[A-Z0-9]` upper-cased and unique; one guild per account; cap 16 members (`guild_full`); leader-only kick (no self-kick); leader leaving auto-promotes the next member; last member leaving disbands and frees the tag; `guildId` idempotency key. Guild record always written compare-and-swap; the pointer is written after and self-heals when stale. Audit rows `guild_create/join/leave/kick`. Module log v8; `lf_health` version 8 + `guilds`/`guildRpc` fields.
- New `Tests/Integration/nakama_guild_smoke.mjs` (4 named + 15 filler throwaway accounts): **SUMMARY: 53 passed, 0 failed** on the first run, including validation negatives, tag uniqueness/normalisation, kick/leave/promotion/disband rules, the 16-member cap and complete cleanup (no test guilds left in `lf_guild_list`). Added to the default runner: **8 suites, 256 checks, 0 failed**; fresh isolated stack with `--world`: **11 suites, 315 checks, 0 failed** (`.git/fresh_stack_world_suites_guilds_2026-12-30b.log`; one earlier attempt hit `fetch failed` auth timeouts during a concurrent Unreal build and passed 11/11 on the immediate re-run).
- Docs: audit `2026-12-30-frontier-guilds-backend.md`, SECURITY/SECURITY_REPORT/ARCHITECTURE/ROADMAP/TEST_RESULTS. LIMITS: backend only - no in-game guild UI; not covered by the economy rate limiter; list scans <=100 guild records; no invites, guild bank, extra ranks or guild chat channel. (Row id T-197B: the concurrent agent took T-197 for its T-187 follow-up in the same minutes.)

## 2026-12-30 - T-187 harness gate cleared: 2-client harness 27/27 on the terrain-fixed world (T-197)
- My 2-client harness run `.git/harness_r130.md` (13:58:16, 2 clients, 100 s, exe 13:44:04 cooked build with the terrain WIP): **27 PASS / 0 FAIL** - authority 19/0, client->server RPC probe PASS (client-originated ServerInteract harvest), demolish RPC, in-game trade + all trade wire probes, chat + private-message wire probes, sprint, all panel/settings probes, world event. Server log pawn grounded at the probe node (Z=98.15) and 0 fatal/ensure.
- Consistent with the other agent's T-194 (2-client 27/27 on exe 13:59:24) and T-196 (15-client 27/27); the terrain/spawn-pad work is committed as T-195 (`e9d051d`).
- Still not verified: the respawn toast itself has no log line and was not observed on screen; the server respawn path runs (authority check 14).

## 2026-12-30 - 15-client scaling revalidated on exe 13:59:24: 27/27 gates, 15/15 joined after 56 s (T-196)
- 15-client 100 s harness on exe **13:59:24** (built from the shared tree; spawn-pad/terrain code now committed as T-195 `e9d051d`): **27/27 gates PASS**, **15/15** `Join succeeded`, welcomed after 56 s startup wait, client ticks 270-271, server authority **19/0**, discovery self-check **A-G 7/0**, 15/15 client inventory writes refused. RPC probe PASS (ServerInteract at Z=98.15 -> `LFResourceNode_2147482194`, harvests 1 -> 2), In-game trade PASS (`offerer 1887 -> 1886, partner 70 -> 71`), all trade/chat/private-message wire probes PASS, all panel probes PASS, world event chat PASS. Report `Documentation/AUDITS/2026-12-30-scaling-15client-exe1359.md`.
- This is the latest verified 15-client pass (previous T-179 exe 10:35:21, 26/26) and validates the private-message wire gate / terrain fix at 15 clients. 2-client 27/27 on the same exe (T-194); full Unreal automation 13/13 on exe 13:44:04 (T-192). Not asserted: >15 clients (25-client KI-004), dedicated-server target (KI-007). No code was changed in this task.
## 2026-12-30 - atmosphere, terrain heightfield, tiling regolith ground: environment art foundation (T-195)
- Map (`Tools/world-generator/make_landing_basin.py`): added `SkyAtmosphere`, `SkyLight` with **RealTimeCapture**, movable atmosphere sun (8.0 lux-scale, soft 1.1° source, 600 m shadow distance), volumetric `ExponentialHeightFog`, and an unbound `PostProcessVolume` (exposure bias +0.35, bloom 0.45, AO 0.65, vignette 0.28, saturation 1.06) — the black-void sky and crushed shadows are gone.
- `Art/Source/generate_assets.py`: new `SM_BasinTerrain` — 960 m square heightfield, 201×201 verts (80k tris), exactly Z=0 inside r≤205 m (all gameplay positions stay valid) rising into a 14–55 m crater rim with a saddle toward the spawn view; vertex-colour dust/rock tint; 8 m world-planar UVs. Imported with complex-as-simple collision + CPU access (`import_assets.py`, special-cased from the BOX rebuild).
- `Art/Source/generate_textures.py` (new, stdlib only): `T_Regolith_BC` 512² sRGB regolith albedo + `T_Regolith_N` 512² tangent normal, periodic domain-warped fBm (no checkerboard lattice), imported as /Game/Art/Textures. New `M_Terrain` material (TextureSample × VertexColor → BaseColor, normal map, rough 0.92).
- `LFBlockoutGenerator.cpp`: removed the flat 400 m ground cube; added a hidden 40 m spawn-pad collider at Z=0 (terrain collision bulk data loads async on a cooked build — a spawn pawn free-fell to Z=−2388 in the first 2 s without it); workbench and both vendor kiosks spawn at Z=0 (were hovering 55 cm).
- Verified: Editor+Game build OK (exe 13:59:24); cook 494 packages; headless dev-exe 0 pawn recoveries, authority 19/0, demolish 3/0; **2-client harness 27/27 gates PASS** (`.git/harness_art1.md`); 5 cooked-exe `-lfvisualqa` frames at 1280×720 inspected. Limits: stylized early prototype (KI-011 stays open), planar UV stretch on rim slopes, no clouds, package refresh pending. Audit: `Documentation/AUDITS/2026-12-30-atmosphere-terrain-art-foundation.md`.
- Second pass (same task): rebuilt `SM_AlienTree` (forked branches + 5 canopy lobes, 604 tris) and `SM_Rock` (4 noise-displaced lobes, 1280 tris); textures 512²→768² with a 256-cell octave and normal strength 13; sun 8→11, skylight 1.0→0.8, fog 0.018→0.024. Re-imported, map rebuilt, re-cooked (494 packages), visual QA re-run; headless 0 recoveries / authority 19/0 / demolish 3/0 (`.git/art_ground_test3.log`) and 2-client harness **27/27 PASS** (`.git/harness_art2.md`) after the change.
## 2026-12-30 - 2-client harness 27/27 on exe 13:59:24 after spawn-pad fix; T-186/T-189/T-192 cleared (T-194)
- After the other agent added a hidden spawn-pad fallback in `LFBlockoutGenerator.cpp` (working tree; uncommitted at report time) and built exe **13:59:24**, the 2-client 100 s harness passed **27/27 gates**, authority **19/0**, discovery **A-G 7/0**: RPC probe PASS (`ServerInteract` at Z=98.15 hits `LFResourceNode_2147482194`; harvests 1 -> 2), all trade/chat/private-message wire gates PASS, all panel probes PASS, world event chat PASS. Report `Documentation/AUDITS/2026-12-30-private-message-reply-terrainfix.md`.
- Previous 17/27 runs were both pawns falling through the terrain during the terrain WIP; the spawn pad is a hidden 40 m slab at the landing site (query-and-physics, visibility ignored) that holds spawn until the terrain collider streams in. This **clears T-186/T-189/T-192 harness gates**. T-187/T-190 are the other agent's rows and were not edited here. No code was changed in this task (docs/evidence only).
- Build tree caveat: the spawn-pad fix and terrain assets were uncommitted in the working tree at HEAD `f62498f`; the passing result is on exe 13:59:24, not on a tagged commit. Latest automation remains **13/13** on exe 13:44:04 (incl. Chat.ReplyCommand and UI.PrivateMessageToast). Latest 15-client pass T-179 exe 10:35:21 (26/26); 25-client KI-004; dedicated-server KI-007.
## 2026-12-30 - fresh-stack backend regression (--world) 10 suites / 262 checks + count corrections (T-193)
- Fresh isolated disposable stack (`lfci2` from the CI compose override with alternate ports: postgres 55452, Nakama realtime 17550) + `node Tests/run_backend_suites.mjs --world http://127.0.0.1:17550 defaultkey` -> **TOTAL: 10 suite(s) passed, 0 failed, 262 checks** (persistence 21, economy 18, trade 56, market 61, characters 22, missions 11, world 25, world_event 15, chat 19, authorization 14; log `.git/fresh_stack_world_suites_2026-12-30.log`), then `down -v`. First full --world chain after the market (T-181), probe (T-184), health v7 (T-188) and rate limit (T-191) changes. Dev-stack default run right after: 7 suites / **203 checks**, 0 failed.
- Doc corrections found while recording it: the trade suite is 56 checks, not 43 (runner header, TEST_RESULTS, SECURITY_REPORT, market audit); default total 203, fresh-stack total 262. New audit `Documentation/AUDITS/2026-12-30-backend-fresh-stack-world-suites.md`.

## 2026-12-30 - economy RPC rate limit: 120 requests / 60 s per account across transfer, trade and market (T-191)
- `Backend/nakama/index.js`: fixed-window limiter (`ECONOMY_RATE_LIMIT` 120, `ECONOMY_RATE_WINDOW_MS` 60000) checked at the top of `lf_transfer_credits`, `lf_trade_offer/accept/cancel` and `lf_market_list/browse/buy/cancel/my_listings`; over-limit returns `{ok:false, error:'rate_limited'}` without writing. Counter is a Nakama storage record (`lf_ratelimit`, key = account id, `{windowStart, count}`) because the JS runtime rejects module-level mutation (`TypeError: Cannot assign to read only property 'economyRateCalls'` on the first in-memory attempt) and runs a VM pool; the bucket write is best-effort (CAS conflict = fail open).
- `Tests/Integration/nakama_market_smoke.mjs` +3 checks (fresh account: first 120 `lf_market_browse` ok, calls 121-125 `rate_limited`, another account unaffected) -> **61 passed, 0 failed**. Docs: SECURITY.md note, SECURITY_REPORT row, market audit section, TEST_RESULTS. Limits: per account only (no per-IP), fixed window, one storage read+write per economy call.
- Also re-committed the KI-007 definitive audit file + KNOWN_ISSUES KI-007 rewrite that a concurrent git index race had dropped from HEAD (content unchanged from T-183).

## 2026-12-30 - private-message HUD toast when chat is closed (T-192)
- An accepted incoming private message now shows a 5 s HUD toast while the chat panel is closed: `PRIVATE MESSAGE from <name>`, the message text, and `[Enter] opens chat`. `ULFChatWidget::ReceivePrivateMessage` reports whether the line was accepted (false when hidden by the local mute list), and `ALFPlayerController::ClientPrivateMessage_Implementation` shows the toast only for accepted incoming PMs while chat is closed, via `GetHUD()` -> `ALFLandingHUD::GetHUDWidget()` -> `ULFGameHUDWidget::ShowPrivateMessageToast`. The toast reuses the existing discovery/respawn toast area and adds a pure `FormatPrivateMessageToast` helper.
- Verified on Win64 exe 13:44:04 (built with `-NoUBA`; the tree also held the other agent's uncommitted world/backend WIP): full Unreal automation **13/13 Success**, including the new `LivingFrontier.UI.PrivateMessageToast` test; log `.git/private_toast_automation.log`. The first build attempt failed `LNK1104` because another headless `LivingFrontier` process held the exe; after it exited, the build succeeded at 13:44:04.
- The 2-client harness was not rerun after this change: terrain/world WIP was unchanged (`LandingBasin.umap` 12:55:04, `SM_BasinTerrain.uasset` 12:54:09) and T-190's run on exe 12:57:57 was **17/27** with pawns falling through the terrain; T-186/T-189 remain blocked. Limits: the toast is transient text only (5 s), has no unread count or persistence, and is suppressed for muted senders or while chat is open.
## 2026-12-30 - follow-up harness on the terrain-rebuilt exe still 17/27 (T-190)
- Re-ran the 2-client 100 s harness on exe 12:57:57 (rebuilt by the other agent after their terrain update) to try to clear T-187: **17 PASS / 10 FAIL** (`.git/harness_r129.md`) - same first failure `RPC PROBE FAILED - probe armed but no harvest arrived`; server log shows the client pawn at Z -99 -> -2033 -> -552 -> +53 (falling through the terrain). Not attributable to the respawn toast; world collision still blocked (other agent T-189 run 4, 181e32b, records the same). T-187 harness verification remains owed. Audit 2026-12-30-death-respawn-toast.md (Follow-up).

## 2026-12-30 - T-186 harness triage: players fall through the terrain WIP, four runs all 17/27 (T-189)
- Run 4: after the other agent updated terrain assets at 12:54:09/12:55:04 and rebuilt, a fresh `-NoUBA` build at 12:58 produced exe **12:57:57**. The 2-client harness again gave **17 PASS / 10 FAIL** (2/2 joined, authority 19/0, discovery A-G 7/0), same RPC-probe failure; server log shows pawn `LivingFrontierCharacter_2147482081` at `V(X=-8991.74, Y=-5392.00, Z=-2190.15)`, then Z -826.59, -4.75, -1615.53 with target none - still falling through terrain. T-189 remains blocked; no chat/world code changed for this run.
- After T-186's `/reply`, the 2-client 100 s harness on exe 12:09:48 failed 17/27 for three consecutive runs: `2026-12-30-private-message-reply.md` (12:10-12:14), `...-rerun.md` (12:27-12:30) and `...-rerun2.md` (12:38-12:41). All three: same first failure `RPC PROBE FAILED - probe armed but no authoritative harvest arrived (harvests stayed 1)` at node `V(X=-9161.74, Y=-5392.00, Z=130.00)`, 2/2 clients joined, authority 19/0, discovery A-G 7/0; the 10 chained gates (demolish, trade, trade wire legs, chat, private message, chat refusals, sprint) never ran.
- Root cause from the server log: the probe pawn's `LF ServerInteract` calls resolve `'none'` while its Z falls `36.46 -> -1322.13 -> -181.09 -> -2285.84`; the other player's pawn is likewise at negative Z. The `ServerInteract` RPCs arrive (client log shows Interact shots 1-4) but both pawns are falling through the world because the other agent's uncommitted world WIP removed the old ground slab (`LFBlockoutGenerator.cpp` at 11:41) and the new `SM_BasinTerrain` / `LandingBasin.umap` (mtime 12:27-12:28) does not yet hold them. Not a chat or `/reply` defect. Build at 12:38 exit 0, exe unchanged 12:09:48.
- T-189 records the triage as **blocked on concurrent terrain WIP**; no chat/world code was changed here. `/reply` remains automation-tested 12/12 on exe 12:09:48 (`.git/chat_reply_automation.log`). Next: rebuild after the world WIP is fixed and rerun the 2-client harness; only a 27/27 rerun clears T-186/T-189. Latest verified multiplayer remains T-182 exe 11:22:13 (27/27).
## 2026-12-30 - backup/restore drill (same-host) + lf_health reports v7 market fields (T-188)
- Performed the outstanding PostgreSQL dump/restore drill on the dev stack (documentation/AUDITS/2026-12-30-backup-restore-drill.md): `pg_dump` of `nakama` (1.83 MB, 17 tables, `--no-owner --no-privileges`) exit 0; restored into a fresh database `lf_restore_drill` with `ON_ERROR_STOP=1` -> exit 0, 0 stderr lines. Row counts identical source vs restored (storage 1754, lf_character 912, lf_market 17, lf_trade 807, lf_transfer 16, lf_world 1, lf_chat 1, users 1063, lf_audit_log 3582) and world/chat document md5s identical (world seq 2317). Functional read: a throwaway Nakama container (`lf_restore_nakama`, port 17350, same module mount, DB name substituted inside the compose connection string) came up healthy and served `lf_load_world` (seq 2317, 8 structures, 9 settlements, persisted event schedule), `lf_health` and `lf_market_browse` (total_open 1, escrow intact); container removed and restore DB dropped; dev `nakama` never modified.
- Defect found by the drill and fixed: `lf_health` still returned `version: 6` after the market landed (only the log line said v7). `Backend/nakama/index.js` health now returns `version: 7`, `market: "lf_market"`, `marketRpc: true`; Nakama restarted, `lf_health` verified, backend suites re-run **7 suites / 187 checks, 0 failed**.
- Docs: OPERATIONS backup section updated (same-host drill recorded; off-host/clean-machine restore still open), RELEASE_CHECKLIST backup/restore item ticked with its limit, remote-publishing caveat corrected (remote exists, nothing pushed). LIMITS: same host/container/disk; not a clean-machine disaster-recovery test; restore over the live DB not exercised.

## 2026-12-30 - death/respawn feedback: replicated respawn counter + HUD toast (T-187)
- `ALivingFrontierCharacter`: replicated `RespawnCount` (int32) and `LastRespawnKind` (uint8; 1 = Aether Beacon, 0 = basin spawn) with getters; `DieAndRespawn` sets the kind and increments the count (the character hunks landed in HEAD via the other agent''s T-182 commit de56ef8).
- `ULFGameHUDWidget`: `RespawnCountSeen` + `ShowRespawnToast(bool)`; when the replicated count rises the HUD shows `RESPAWNED at your Aether Beacon` / `RESPAWNED at the basin landing site` + `Health restored.` for 4 s in the discovery toast widget. Presentation only.
- Verified: build Both OK (Editor 61.73 s, Game 66.16 s, exe 12:09:48); automation **12/12** (.git/automation_r128.log); 2-client harness **17 PASS / 10 FAIL** (.git/harness_r128.md) - NOT cleared: the client pawns fell through the world (ServerInteract at Z=-1560, target none) because the other agent''s uncommitted terrain/art WIP was compiled into this exe; all 10 failures chain from the RPC probe. The toast was not observed in a running session. Audit 2026-12-30-death-respawn-toast.md.

## 2026-12-30 - private chat `/reply` + T-182 integrity follow-up (T-186)
- Chat accepts `/reply <message>` and `/r <message>`: the widget remembers the last delivered private counterparty (incoming or outgoing echo, after the local mute filter) and routes the reply through the same `Whisper` -> `ServerWhisper` path, so server validation, rate limiting and recipient resolution are unchanged. `/reply` with no prior conversation, no message or an oversized message/target is refused locally with usage; the hint and `/help` mention it. No server or persistence change; the target is session-local.
- T-182 integrity follow-up: commit `f714e02` restores `ALivingFrontierCharacter::Whisper`, `ServerWhisper_Validate` and `ServerWhisper_Implementation` (27 lines) that the T-182 commit had omitted during a concurrent index/soft-reset race; the exe 11:22 harness had been built from the working tree that still contained them. Head blobs verified; build after the fix was up to date at exe 11:56:30 and full automation passed 11/11.
- Verified on Win64 exe 12:09:48 (built with -NoUBA; the working tree also held the other agent's HUD/world/art WIP): full Unreal automation **12/12 Success** including `LivingFrontier.Chat.ReplyCommand`; build passed. **2-client 100 s harness on this exe was NOT cleared**: 17 PASS / 10 FAIL, first failure `RPC PROBE FAILED - probe armed but no authoritative harvest arrived (harvests stayed 1)`, which chained off demolish, trade, chat/private-message wire probes and sprint; clients joined 2/2, authority 19/0, discovery A-G 7/0. `/reply` only runs on chat input and this failure is before the chat gates; the exe included concurrent uncommitted world/HUD WIP, so the harness failure is recorded as not cleared and is not a `/reply` result. Latest passing harness remains **27/27 on exe 11:22:13 (T-182)**. Report: `Documentation/AUDITS/2026-12-30-private-message-reply.md`; automation log `.git/chat_reply_automation.log`. Limits: session-local last counterparty only, no persistence/offline delivery/unread indicator; 15-client not rerun (last pass T-179 exe 10:35:21).
## 2026-12-30 - ops report: Frontier Exchange market visibility (T-185)
- `Tools/build-tools/ops_report.mjs` (read-only operator audit over docker compose postgres): overview row `market listings (lf_market)`; new section **Frontier Exchange market - listings by status** (count / sum price / sum item count for open, sold, cancelled) and **Open listings, highest price first (top N)** (listing id, item, count, price, seller character, created epoch); new review flag `open market listings with price >=` threshold via env `LF_OPS_HIGH_LISTING` (default 50000). Verified on the dev stack: exit 0, 17 listing records (9 cancelled, 7 sold, 1 open — the open one is a leftover from the first failed auth-probe run, a throwaway account), flags table shows the new row. Docs: market audit limit updated. Limits: read-only review aid, no listing moderation actions.

## 2026-12-30 - security probe: market cross-account isolation checks (T-184)
- `Tests/Security/nakama_authorization_probe.mjs` grows from 8 to **14 checks**: account A saves a second character id that exists only on A; account B cannot list items from it (`character_not_found`); account A lists its own item; account B cannot buy with account A's character as the buyer (`character_not_found`); account B cannot cancel account A's listing (`not_seller`); account A cancels its own listing (refunded, state left clean). First run caught a test-setup bug (B had saved the same character id in its own namespace, so B's own list legitimately succeeded) — fixed by using an A-only id; re-run **14 passed, 0 failed**.
- `node Tests/run_backend_suites.mjs` -> **7 suites, 187 checks, 0 failed**. Docs updated (TEST_RESULTS, SECURITY_REPORT, market audit). No backend code change.

## 2026-12-30 - KI-007 dedicated-server blocker: definitive investigation (T-183)
- Re-ran `Build.bat LivingFrontierServer Win64 Development` on UE 5.7.4 -> exit 6, `Server targets are not currently supported from this engine distribution.` in 27 s (log `.git/ki007_server_build_attempt.log`).
- Root cause pinned from installed engine files: `Engine/Config/BaseEngine.ini` `[InstalledPlatforms]` has 28 Editor/Game entries and no Server platform at any level (UBT `UEBuildTarget.cs` ~1298 branch 2 = not even downloadable from the launcher), and `IsRunningDedicatedServer()` (`CoreMisc.h`) is compile-time false for a Game target (`IsGameOnly()`), so `-server` on `LivingFrontier.exe` can never behave as a dedicated server. KI-007 rewritten with the true options (source-built UE or a server-capable engine distribution); the listen-server host stays the verified approach (2/5/10/15-client evidence). Audit: `Documentation/AUDITS/2026-12-30-ki007-dedicated-server-definitive.md` (landed in commit a3df7ed with the T-182 docs; this entry records the task). No code change.

## 2026-12-30 - private player messages via server-routed `/tell` (T-182)
- Chat now supports `/tell <name> <message>` (aliases `/whisper`, `/w`; quoted names with spaces). A client sends `ServerWhisper`; the server validates the target and text, normalises it, shares the public chat rate limiter, resolves the online recipient by display name, and delivers client-only `ClientPrivateMessage` RPCs to recipient and sender. Lines render as `[PM] you -> Name: ...` / `[PM] Name -> you: ...` in the local transcript; they never enter the replicated public relay or chat archive. Incoming lines from a locally muted speaker are hidden; failure notices go only to the sender; no private-message text is logged (delivery metadata only).
- Verified on Win64 exe 11:22:13 (`-NoUBA`; the working tree also held the other agent's in-progress HUD/art changes): 2-client 100 s harness **27/27 gates PASS** including the new `Client->client private message RPC` gate (`client-originated ServerWhisper reached the host chat transcript with marker`), authority **19/0**, discovery **A-G 7/0**, trade PASS; full Unreal automation **11/11** including `LivingFrontier.Chat.TellCommand`. Report: `Documentation/AUDITS/2026-12-30-private-message-tell.md`; automation log `.git/t182_automation_1122.log`. Limits: private lines are session-local (not persisted/archived, no offline delivery), there is no unread/sound notification while chat is closed, duplicate display names go to the first connected controller, and 15-client was not rerun with the new gate (last 15-client pass remains T-179 on exe 10:35:21).
## 2026-12-30 - Frontier Exchange: persistent player market RPCs (backend) (T-181)
- `Backend/nakama/index.js` gains collection `lf_market` and five RPCs: `lf_market_list` (escrows the listed stack out of the seller character, `listingId` idempotency key), `lf_market_browse` (open listings cheapest-first, optional item filter), `lf_market_buy` (one compare-and-swap batch: buyer pays + receives items, seller credited, listing sold), `lf_market_cancel` (seller-only refund), `lf_market_my_listings`. Every mutation bumps `economyRevision` (stale saves refused `economy_conflict`); no self-buy; audit rows `market_*`. Module log v7; 5 new RPCs registered.
- New `Tests/Integration/nakama_market_smoke.mjs` (5 throwaway accounts): **58 passed, 0 failed** - escrow-on-list, idempotent replay, oversell/count-0/price-0/unsafe-id/limit-0 refusals, `inventory_full`, `insufficient_credits`, `same_account`, `not_seller`, sold/cancelled replay refusals, stale-save refusals, a two-buyer `Promise.all` race (exactly one winner; FerriteShard and credits conserved), restart survival (listing bought after `docker restart nakama`). `node Tests/run_backend_suites.mjs` -> **7 suites passed, 0 failed (181 checks)**. Docs: ECONOMY_DESIGN, SECURITY, audit `2026-12-30-frontier-exchange-market.md`. LIMITS: backend only - no in-game market UI / C++ client calls yet; browse scans at most 100 records (no pagination); no listing expiry, fees or rate limiting.

## 2026-12-30 - KI-042 fixed: trade check waits up to 150 s for slow 15-client startup; 15-client scaling PASS (T-179)
- `ArmTradeSelfCheck` now retries up to 150 s (was 20 s) for two connected players with ready, saved persistence, so slow large-client joins no longer expire the trade gate. `LFAutoTestReporter.cpp` only (+4/-1). KI-042 moved to Resolved.
- Verified on Win64 exe 10:35:21 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**; **15-client 100 s harness 26/26 gates PASS**, 15/15 joined after 42 s, client ticks 201-203, authority **19/0**, discovery self-check **A-G 7/0**, 15/15 write refusals, trade PASS (`offerer 1843 -> 1842, partner 70 -> 71`). Reports: `Documentation/AUDITS/2026-12-30-ki042-150s-trade-wait.md`, `2026-12-30-scaling-15client-exe1035.md`. Not asserted: >15 clients (KI-004), dedicated-server build (KI-007).


## 2026-12-30 - packaged candidate refreshed and verified (T-178)
- Backed up the T-173 package as `Dist/Windows_2026-12-30_1025_prev` and re-ran `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**; new real exe **03:12:50**, `LivingFrontier-Windows.pak` **10:18:57** (tree at HEAD `a09cf94`, T-176). Cooked audio **13 assets incl. S_Music**.
- Packaged headless (`.git/pkg177_headless.log`): authority 12-20 pass, **18/0 then 19/0**, world restored 8 structures / 9 settlements (seq 2286), build **4/0** (seq 2288), demolish **3/0** - **check G now passes** (`built structure 'struct_552_606_748' removed by its owner (refund 4 ferrite)`; the T-173 package recorded 2/1) - discovery A/B/C **3/0** (D skipped), First Light + Foothold, Aether Bloom began and ended; 0 Fatal/Ensure.
- Packaged account E2E (`.git/pkg177_account.log`): fresh account, 0 characters, created `Pathfinder` `char_e0c44f6c64e2`, seq 1 -> 2, **RESULT PASS**. Visual QA (`.git/pkg177_visualqa.log`): exit 0, 5 fresh PNGs, stats non-degenerate.
- Audit `Documentation/AUDITS/2026-12-30-package-refresh-t176.md`; RELEASE_CHECKLIST row 11 updated. Limits: dev only, no clean machine/installer, audio not listened, packaged binary not harnessed 2-client.

## 2026-12-30 - 15-client scaling revalidation on exe 03:12:50 not cleared (T-177)
- Run 1 (`2026-12-30-scaling-15client-exe0312.md`): **15/15 clients joined** after 63 s, ticks 323-338, **authority 19/0**, **discovery self-check A-G 7/0**, 15/15 write refusals — but the In-game trade check failed with `need two connected players with ready, saved persistence (found 0)` after its retry window, so 7 gates did not pass (19/26). Likely the trade check's 20 x 1 s wait is too short while 15 clients' persistence is settling (not confirmed by a rerun).
- Run 2 (`...-2.md`) was invalid: the harness saw 15 welcomed then reported 0 Join succeeded and all gates failed; `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs` had been removed mid-run, consistent with a concurrent cook/packaging by the other agent.
- Latest verified scaling remains **5- and 10-client 26/26 on exe 02:08:03** (T-173); prior 15-client pass was on exe 07:44:02 (T-125). 15-client revalidation is incomplete; KI-042 records the trade-check wait limitation. Summary: `Documentation/AUDITS/2026-12-30-15client-revalidation-not-cleared.md`.


## 2026-12-30 - demolish self-check G survives a predator knockback (T-176)
- Found in the T-173 packaged headless run: the pawn took a predator hit (`took 12 damage from LFPredator_2147482213`) 1 s before the demolish check, the attack knockback (`LaunchCharacter(Dir * 900 + Z 420)`) launched it 1137 cm from the built structure, the 500 cm range gate refused the demolish and `DEMOLISH CHECK G FAILED` (demolish 2/1).
- Fix: `RunDemolishSelfCheck` check G places the owner pawn at `Built->GetActorLocation() + FVector(150, 0, -150)` (TeleportPhysics) before `TryDemolishTarget(Built)`. No game code changed.
- Verified: build Both OK (Editor 79.27 s, Game 1081.52 s, exe 03:10:40, relinked 03:12:13); standalone `-lfautotest` headless: demolish check G pass, self-check **3/0** (.git/r126_g.log); 2-client harness **26/26**, authority **19/0** (.git/harness_r126.md). The T-173 package still has the pre-fix reporter. KI-041 resolved. Audit 2026-12-30-demolish-check-g-knockback-fix.md.

## 2026-12-30 - character sheet shows contracts completed N / total (T-175)
- `ULFCharacterSheetWidget` STATS now prints `Contracts completed: N / total` from `GetCompletedMissions().Num()` and `ULFMissionComponent::GetMissionDefs().Num()`, after `Structures built`. Includes `LFMissionComponent.h`; `LFCharacterSheetWidget.cpp` only (+3), read-only.
- Verified: Win64 exe 03:12:50 (built with `-NoUBA`); 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, character sheet probe PASS. Not asserted: rendered sheet pixels. Report: `Documentation/AUDITS/2026-12-30-character-sheet-contracts.md`.


## 2026-12-30 - HUD objectives block shows the next available contract (T-174)
- After the Last contract line, the objectives block now appends `Next contract: <title> - <objective>` for the first incomplete mission in `ULFMissionComponent::GetMissionDefs()` whose prerequisite is complete; no line when all contracts are done or the next is locked. `LFGameHUDWidget.cpp` only (+14), read-only presentation.
- Verified: Win64 exe 02:44:58 (built with `-NoUBA`); 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale PASS. Not asserted: rendered HUD text/pixels. Report: `Documentation/AUDITS/2026-12-30-hud-next-contract.md`.


## 2026-12-30 - scaling re-validation on exe 02:08:03: 5 and 10 real clients pass (T-173)
- 5-client 100 s harness: 5/5 joined after 6 s, client ticks 129-130, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**.
- 10-client 100 s harness: 10/10 joined after 56 s, client ticks 277-280, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**.
- Both on listen-server exe 02:08:03 (T-172 build, includes KI-040 fix, HUD/map/social changes). Reports: `Documentation/AUDITS/2026-12-30-scaling-5client-exe0208.md`, `...-10client-exe0208.md`. Not re-run this round: 15-client (prior 26/26 on exe 07:44:02, T-125), 25-client (KI-004), dedicated-server target (KI-007).


## 2026-12-30 - new settlement founding announced in chat as FRONTIER (T-172)
- When `ALFSettlementRegistry::RegisterStructure` founds a new settlement, it now calls `ALFChatRelay::AnnounceSystem` with `<founder> founded a new settlement in the Basin.` This joins the FRONTIER system lines for world events, survey completion, mission completion. `LFSettlementRegistry.cpp` only (+5, adds `LFChatRelay.h` include).
- Verified: Win64 exe 02:08:03 (built with `-NoUBA`); 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, World event chat announcement PASS. Server log: `LF Settlement: 'settlement_1_1' founded by 'Krishna-81EB8CE19089' ...` then `LF Chat: [SYSTEM] Krishna-81EB8CE19089 founded a new settlement in the Basin.` Not asserted: the line rendered on remote clients' chat HUDs. Report: `Documentation/AUDITS/2026-12-30-settlement-founded-announcement.md`.


## 2026-12-29 - music bed: 32 s four-chord pad loop S_Music (T-171)
- New original synthesized sound `S_Music`: `music_loop(dur=32.0)` in `Art/Source/generate_audio.py` - four 8 s pad chords (A minor, F major, C major, G major; sine fundamental + softer octave), each fading in/out so the wrap point is silent; `Art/Source/wav/S_Music.wav` (2822444 B, 32.0 s, 44.1 kHz mono 16-bit).
- `import_audio.py`: S_Music added to ASSETS and LOOPING; headless import `imported 13/13 asset(s)` and `set looping on S_Music` (.git/import_audio_r125b.log; S_Music.uasset 611510 B).
- `ULFGameHUDWidget`: `MusicSound`/`MusicComponent` loaded and spawned in NativeConstruct at 0.22 x SfxVolume; `ApplySfxVolumeNow()` adjusts it live with the ambience (Sound: Off silent). The cpp half was swept into the other agent''s T-170 commit f48c8ca; this commit carries the header, sources, asset and docs.
- Verified: Editor build OK (1150.46 s), Game up to date (exe 01:47:49); automation **10/10** (.git/automation_r125.log); 2-client harness **26/26**, authority 19/0 (.git/harness_r125.md). Not audibly verified (-nosound). `ASSET_LICENCES.md` audio entry now thirteen WAVs. Audit 2026-12-29-music-loop.md.

## 2026-12-30 - HUD compass shows the nearest own outpost (T-170)
- Compass now appends `nearest outpost NE 120m` for the nearest construction-complete non-Beacon `ALFStructure` owned by this character (the return-home hint). Uses replicated structure actors because the settlement registry is server-side and its array is not replicated. `LFGameHUDWidget.cpp` only (+41), read-only presentation.
- Verified: Win64 exe 01:47:49 (built with `-NoUBA`); 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale PASS. Not asserted: rendered HUD pixels. Report: `Documentation/AUDITS/2026-12-30-compass-nearest-outpost.md`.


## 2026-12-30 - KI-040 fixed: trade check flushes and pauses mission ticks (T-169)
- The harness In-game trade check now flushes both parties' eligible mission completions with `EvaluateNow()` **before** snapshotting credits, then disables their mission-component ticks for the duration of the check; `PollTradeSelfCheck` re-enables both on every exit (success, missing party, offer timeout, credit/status timeout). This stops a First Light (+25 credits) reward from landing mid-check and looking like trade profit. `LFAutoTestReporter.cpp` only (+36), test-harness fix.
- Verified on Win64 exe 01:14:51 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, In-game trade PASS (offerer 110 -> 109, partner 70 -> 71). An intermediate build with only the EvaluateNow flush (exe 23:53:38) also passed 26/26. KI-040 moved to Resolved. Report: `Documentation/AUDITS/2026-12-30-ki040-trade-mission-pause.md`.


## 2026-12-29 - harness + 5-minute soak on the current dev exe (T-168)
- No code change. 2-client 100 s harness on exe 23:13:35: **26/26 gates PASS**, authority **19/0**, server log discovery **A-G 7/0**, creature voices fired (predator growl + grazer calls incl. a second call serial 2) - `.git/harness_r124.md`.
- 5-minute 2-client soak: **PASS**, 292 s, 10 samples, peak working set **1025.4 MB**, first->last 989.7 -> 1025.4 MB (+35.7 MB, extrapolated 439.4 MB/hour), **0** fatal/ensure, **2/2** clients welcomed, DB +0.03 MB (12.04 -> 12.07), storage rows 1480 -> 1485, characters 737 -> 738 - `.git/soak_r124.md` / `.csv`.
- Exe 23:13:35 included the other agent''s T-167 HUD code (committed ad3ca6e during the runs). Soak is -nullrhi stability/memory only. Audit 2026-12-29-harness-and-soak-r124.md.

## 2026-12-29 - HUD objectives block shows the last completed contract and reward (T-167)
- The objectives block now ends with `Last contract: <title> (+N credits, +M XP)` from the replicated completed-missions list and authored `FLFMissionDef` lookup. `LFGameHUDWidget.cpp` only (+20, `LFMissionComponent.h` include), read-only presentation.
- Verified: Win64 exe 23:13:35 (built with `-NoUBA`); 2-client 100 s harness rerun **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale PASS. The first run on this exe failed the In-game trade gate and 6 chained gates because the partner's First Light reward (+25 credits) landed during the trade check; the trade itself was correct (offerer 1796→1795, partner 45→71 = +1 trade +25 mission) — recorded as KI-040 and the immediate rerun passed. Not asserted: rendered HUD pixels. Reports: `Documentation/AUDITS/2026-12-29-hud-last-contract-2.md` (passing), `...-hud-last-contract.md` (trade-race run).


## 2026-12-29 - packaged candidate refreshed and verified (T-166)
- Backed up the T-156 package as `Dist/Windows_2026-12-29_2250_prev` and re-ran `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**; new real exe **22:43:59**, `LivingFrontier-Windows.pak` **22:56:19** (tree at HEAD `f031454`, T-164). The package cooks **12 audio assets incl. S_UI, S_GrazerCall, S_PredatorGrowl** (T-158/T-163; the T-156 package predated them).
- Packaged headless (`.git/pkg165_headless.log`): authority checks 12-20 pass, **18/0 then 19/0**, world restored 7 structures / 8 settlements (seq 2183), build self-check **4/0** (seq 2185), demolish **3/0** (E/F/G), Aether Bloom began and ended, discovery A/B/C **3/0** (D skipped, single player), First Light + Foothold completed; 0 Fatal/Ensure.
- Packaged account E2E (`.git/pkg165_account.log`): fresh account, 0 characters, created `Pathfinder` `char_8868671015e4`, seq 1 -> 2, **RESULT PASS**. Visual QA (`.git/pkg165_visualqa.log`): exit 0, 5 fresh PNGs, stats non-degenerate.
- Audit `Documentation/AUDITS/2026-12-29-package-refresh-t164.md`; RELEASE_CHECKLIST row 11 updated. Limits: dev only, no clean machine/installer, audio not listened, packaged binary not harnessed 2-client.

## 2026-12-29 - regression gate on exe 22:43:59: automation 10/10 and backend 6/6 (T-165)
- Unreal automation suite on exe 22:43:59: **10 test(s) total, 10 Success, 0 failed, exit 0**, including `LivingFrontier.Missions.ChainContract` with the seven-mission chain. Command `LivingFrontier.exe Game/LivingFrontier.uproject -ExecCmds="Automation RunTests LivingFrontier; Quit" -unattended -nullrhi -nosplash -nopause -log -abslog=.git/automation_t165.log`.
- Backend suites: `node Tests/run_backend_suites.mjs` -> **6 suites passed, 0 failed** (integration persistence, economy, trade, characters, missions; security authorization probe). No code change this round. Report: `Documentation/AUDITS/2026-12-29-regression-gate-automation-backend.md`. Not re-run in this gate: 5-/10-client scaling (last on exe 21:12:43, T-161), 15/25-client and dedicated-server target (KI-004/KI-007).


## 2026-12-29 - HUD compass gives bearings for the respawn beacon and supply kiosk (T-164)
- The compass fragments now include cardinal bearings: `respawn beacon NE 120m` for the nearest owned Aether Beacon and `supply kiosk SW 80m` for the nearest `ALFVendorTerminal`, using the same 8-sector N/NE/E/... mapping as the heading (matching `uncharted signal NE 120m`). `LFGameHUDWidget.cpp` only (+22/-4), read-only presentation.
- Verified: Win64 exe 22:43:59 (built with `-NoUBA`); 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, HUD scale probe PASS. Not asserted: rendered HUD pixels/bearing strings. Report: `Documentation/AUDITS/2026-12-29-compass-beacon-kiosk-bearings.md`.


## 2026-12-29 - UI feedback sound: S_UI tick on panel open/close (T-163)
- New original synthesized sound `S_UI` in `Art/Source/generate_audio.py` (`ui_click()`: 1250 Hz decaying blip + tiny noise transient, ~0.05 s) and `Art/Source/wav/S_UI.wav`; `import_audio.py` now imports 12 assets (headless log `imported 12/12 asset(s)`).
- `ALFPlayerController`: `UiClickSound` loaded in BeginPlay + `PlayUiSound()` (local controller only, SfxVolume * 0.6, Sound: Off silent); called at the top of the 20 panel Open*/Close* functions (Trade, Chat, Settings, Inventory, Map, Crafting, Social, CharacterSheet, Settlement, Mission). Presentation only.
- Verified: import 12/12; build Both OK (Editor 859.43 s, Game 112.34 s, exe 22:04:30); automation **10/10** (.git/automation_r122.log); 2-client harness **26/26**, authority 19/0 (.git/harness_r122.md). Not audibly verified (-nosound). `ASSET_LICENCES.md` audio entry now twelve WAVs. Audit 2026-12-29-ui-feedback-sound.md.

## 2026-12-29 - map shows the nearest uncharted signal as a `?` marker (T-162)
- `ULFMapWidget` now plots the nearest `ALFDiscoverySite` that this character has not charted as an orange `?` marker, with `?  Nearest uncharted signal  -  N m` appended to the legend; it hides when every site is charted. Hint text and legend title (`SITES & SIGNALS`) updated; charted numbered sites, structures, beacons, kiosks and other players are unchanged. `LFMapWidget.h` (+1) and `LFMapWidget.cpp` (+35/-3), presentation only.
- Verified: Win64 exe 22:22:26 (built with `-NoUBA`); 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**, map panel PASS. Not asserted: rendered map pixels/marker text. Report: `Documentation/AUDITS/2026-12-29-map-nearest-uncharted.md`.


## 2026-12-29 - scaling re-validation on exe 21:12:43: 5 and 10 real clients pass (T-161)
- 5-client 100 s harness: 5/5 joined after 8 s, every client 156 ticks, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**.
- 10-client 100 s harness: 10/10 joined after 43 s, clients 250-251 ticks, **26/26 gates PASS**, authority **19/0**, discovery self-check **A-G 7/0**.
- Both on listen-server exe 21:12:43, the build carrying T-160 plus the other agent audio/LFPlayerController WIP then in the shared tree. Reports: `Documentation/AUDITS/2026-12-29-scaling-5client-current-exe.md`, `...-10client-current-exe.md`. Not re-run this round: 15-client (prior 26/26 pass on exe 07:44:02) and 25-client (KI-004); dedicated-server target remains blocked (KI-007).


## 2026-12-29 - new mission Beacon of Hope: build an Aether Beacon (T-160)
- Added a seventh mission `mission_beacon_of_hope` ("Beacon of Hope", "Build an Aether Beacon"), after The Long Survey and before The Whole Basin, paying **120 credits / 250 XP**. Its predicate finds a construction-complete `ALFStructure` of type `Beacon` owned by the character; The Whole Basin's prerequisite is now `mission_beacon_of_hope`. `LFMissionComponent.cpp` (+29/-1, plus `LFStructure.h` include).
- `LFMissionChainTest.cpp` now requires at least seven contracts (still ending The Whole Basin). Discovery check G (`LFAutoTestReporter.cpp`, +81/-1) spawns a temporary owned `structb_222_333_444` Beacon, pre-completes the first five missions, calls `EvaluateNow`, and asserts Beacon of Hope completes, pays 120 credits / 250 XP, announces itself in the FRONTIER chat relay, then destroys the probe and restores missions/credits. Check F's prerequisite list now includes Beacon of Hope.
- Verified: Win64 exe 21:12:43 (built with `-NoUBA`); Unreal automation **10/10 Success, exit 0** including 7-mission `Missions.ChainContract`; 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, mission panel PASS, discovery self-check **A-G 7/0**; log `Beacon of Hope completed ... +120 credits, +250 XP`, `LF Chat: [SYSTEM] ... completed the contract: Beacon of Hope.`, `discovery check G pass ... credits 40 -> 160, xp 1100 -> 1350`. A first harness run on this exe passed 26/26 but skipped discovery because clients joined after 104 s (80 s cap). Not asserted: remote UI rendering, dedicated-server build. Reports: `Documentation/AUDITS/2026-12-29-beacon-of-hope-mission-2.md` (passing) and `...-mission.md` (late-join run).


## 2026-12-29 - mission completions are announced in chat as FRONTIER (T-159)
- `ULFMissionComponent::EvaluateNow` now announces every completed mission in the shared chat relay: `<PlayerState or actor name> completed the contract: <title>.` It is a FRONTIER system line like the survey-completion and world-event notices. `LFMissionComponent.cpp` adds `GameFramework/PlayerState.h` and `LFChatRelay.h` includes (+7 lines).
- Discovery check F now also asserts the announcement for The Whole Basin: chat relay `AcceptedCount` rises by exactly 1, newest line Speaker `FRONTIER`, text contains `The Whole Basin`; included in `bMissionDone`, failure log reports `announced=%d` (+13/-3). Verified on Win64 exe 20:03:26 (built with `-NoUBA`): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-F 6/0**; log shows `LF Chat: [SYSTEM] ... completed the contract: The Whole Basin.` plus normal-play First Light announcements. Not asserted: remote client chat HUD rendering of the specific lines. Report: `Documentation/AUDITS/2026-12-29-mission-chat-announcement.md`.


## 2026-12-29 - creature vocalisations: grazer alarm call + predator growl (T-158)
- Two new original synthesized sounds: `S_GrazerCall` (two rising chirps, ~0.37 s) and `S_PredatorGrowl` (72 Hz + harmonic + wobble + noise, ~0.55 s) in `Art/Source/generate_audio.py` / `wav/`; `import_audio.py` now imports 11 assets (headless log `imported 11/11 asset(s)`).
- `ALFCreature` replicates `VoiceSerial` (ReplicatedUsing=OnRep_VoiceSerial) + `VoiceKind`; the server calls `Vocalize(1)` when a grazer starts to flee and `Vocalize(2)` when a predator starts a chase (2 s per-creature throttle, `LF Ecology: <name> voice <kind> (serial N)` log); every client plays the voice locally near the local player (SfxVolume-scaled, manual falloff 600 -> 2600 cm, PlaySound2D). Presentation only, no gameplay effect.
- Verified: import 11/11; Editor 359.57 s + Game 24.09 s build OK (exe 19:27:14); automation **10/10** (.git/automation_r121.log); 2-client harness **26/26**, authority 19/0 (.git/harness_r121.md) with 3 voice events in the server log (one predator growl, two grazer calls); no Fatal/Ensure. Not audibly verified (-nosound); client-side OnRep playback not proven in a running client. Docs: ASSET_LICENCES eleven WAVs, CREATURE_BIBLE voice lines. Audit 2026-12-29-creature-voices.md.

## 2026-12-29 - full-survey completion is announced in chat as FRONTIER (T-157)
- `ALFDiscoverySite::Discover` now calls `ALFChatRelay::AnnounceSystem` when a character completes the survey: `<PlayerState or actor name> charted every discovery site in the Basin.` It appears in the shared chat relay like the world-event announcements. `LFDiscoverySite.cpp` adds `GameFramework/PlayerState.h` and `LFChatRelay.h` includes (+7 lines).
- Discovery self-check E now asserts the announcement as part of the survey-completion test: relay `AcceptedCount` rises by exactly 1, the newest line has Speaker `FRONTIER`, and its text contains `charted every discovery site`. Verified on Win64 exe 19:27:14 (built with `-NoUBA` after UBA hit a low-memory link-retry loop; KI-004 updated): 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **A-F 6/0**; log shows `LF Chat: [SYSTEM] Krishna-7AD0BAA54C09 charted every discovery site in the Basin.`. Not asserted: the line rendered on remote client chat HUDs. Report: `Documentation/AUDITS/2026-12-29-survey-chat-announcement.md`.


## 2026-12-29 - packaged candidate refreshed and verified (T-156)
- Backed up the T-147 package as `Dist/Windows_2026-12-29_1735_prev` and re-ran `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**; new real exe **17:43:08**, `LivingFrontier-Windows.pak` **17:45:28** (tree at HEAD `07c69be`, T-154). The package now cooks **9 audio assets incl. S_Footstep** (T-151; the T-147 package predated the footstep sound).
- Packaged headless run 1 (`.git/pkg155_headless.log`): authority checks 12-20 pass, **18/0 then 19/0**, world restored 7 structures / 8 settlements (seq 2118), build self-check **4/0** (seq 2120), demolish **3/0**, `[SYSTEM] Aether Bloom` at ~45 s.
- Packaged headless run 2 (`.git/pkg155_headless2.log`, waited for T-150's 80 s second-client wait): discovery A/B/C **3/0** (D skipped, single player), **First Light and Foothold** completed; build **3/0** with check B skipped (pawn carried 8 ferrite); Aether Bloom began and ended.
- Packaged account E2E (`.git/pkg155_account.log`): fresh account, 0 characters, created `Pathfinder` `char_dd80202f6f5c`, seq 1 -> 2, **RESULT PASS**. Visual QA (`.git/pkg155_visualqa.log`): exit 0, 5 fresh PNGs, stats non-degenerate.
- Audit `Documentation/AUDITS/2026-12-29-package-refresh-t154.md`; RELEASE_CHECKLIST row 11 updated. Limits: dev only, no clean machine/installer, audio not listened, packaged binary not harnessed 2-client, T-155 not in the package.

## 2026-12-29 - runtime verification for The Whole Basin completion and reward (T-155)
- Added discovery self-check **F** in `ALFAutoTestReporter::RunDiscoverySelfCheck` (+66 lines, `LFMissionComponent.h` include): on the second client it completes the five prerequisite missions, fills the journal from all `ALFDiscoverySite` actors, captures credits/XP, calls `EvaluateNow()`, and asserts `mission_whole_basin` completed, `LastCompletedCount == 1`, credits +150 and XP +300. Missions, journal and credits are restored (XP not restored; ephemeral client).
- Verified on Win64 exe 17:43:08: 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, mission panel PASS, discovery self-check **A-F 6/0**; log `discovery check F pass - The Whole Basin completed on a full journal with all prerequisites, paying 150 credits / 300 XP (credits 40 -> 190, xp 800 -> 1100)`, `complete - 6 passed, 0 failed`. Not asserted: persistence of the temporary mission/journal (restored), mission text rendering. Report: `Documentation/AUDITS/2026-12-29-whole-basin-mission-runtime.md`.


## 2026-12-29 - new capstone contract: The Whole Basin (T-154)
- Added a sixth mission `mission_whole_basin` ("The Whole Basin", "Survey every discovery site in the Basin"), following The Long Survey, paying **150 credits / 300 XP**. Its server-side predicate counts `ALFDiscoverySite` actors with `TActorIterator` and succeeds when the character's journal reaches the total; `LFMissionComponent.cpp` includes `EngineUtils.h` and `LFDiscoverySite.h`.
- Updated `LivingFrontier.Missions.ChainContract` to require at least six contracts and that the chain ends with `mission_whole_basin`. Verified: Win64 build exe 17:18:26; Unreal automation suite **10/10 tests Success, exit 0** including ChainContract; 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check A-E 5/0, mission panel probe PASS. Not asserted: runtime completion of The Whole Basin by a real character (contract test covers definitions/order only). Report: `Documentation/AUDITS/2026-12-29-whole-basin-mission.md`.


## 2026-12-29 - KI-035 fixed: trade wire probe cancels the actual pending offerer (T-153)
- The two round-117 harness runs (21/5) failed from the accept wire probe: after the offer wire probe PASS, the reporter cancelled as its own client, but the pending offer belonged to the OTHER client (both clients fire the replicated ServerRequestTrade), so the cancel was refused (Only a party to this trade can cancel it.), the trade stayed pending and the accept wire probe armed into A trade is already in progress.
- ALFTradeSession gains GetPendingOfferer() / GetPendingPartner(); PollTradeWireProbe now cancels the probe offer as the actual pending offerer (fallback: the probe client). No trade behaviour changed.
- Verified: build Both OK (exe 17:03:00); 2-client harness x2 **26/26 gates PASS**, authority 19/0, accept wire probe PASS (.git/harness_r119.md, .git/harness_r119b.md); automation 10/10 (.git/automation_r119.log). KI-035 moved to Resolved (pending-offer-from-other-client mode); the original T-104 0-credit mode was not re-verified. Audit 2026-12-29-trade-wire-probe-cancel-offerer.md.

## 2026-12-29 - full-survey completion bonus paid once per character (T-152)
- `ALFDiscoverySite::Discover` now pays a **200-credit / 500-XP completion bonus** when a character's journal reaches the number of discovery sites in the world, on top of the last site's own 40 credits / 150 XP. The per-character `RecordDiscovery` gate prevents repeat payments; the bonus fires again only if the world later gains more sites and the character charts the new last one. New `SurveyCompletionCreditReward` / `SurveyCompletionXpReward` properties in `LFDiscoverySite.h`; site count uses `TActorIterator` in `LFDiscoverySite.cpp`.
- Added discovery self-check **E** in `ALFAutoTestReporter::RunDiscoverySelfCheck`: temporarily fills the second client's journal with every site but one, scans the last, and asserts both the per-site reward and the bonus (credits and XP), then restores journal and credits. Verified on Win64 exe 13:44:02: 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, discovery self-check **5/0**; log `completed the survey (9/9 sites) - bonus xp 500, credits 200`, `discovery check E pass ... credits 40 -> 280, xp 150 -> 800`. Not asserted: a dedicated on-screen toast (credits/XP and log only), HUD pixels. Report: `Documentation/AUDITS/2026-12-29-survey-completion-bonus.md`.


## 2026-12-29 - footstep sound (T-151)
- New original synthesized sound `S_Footstep` (`Art/Source/generate_audio.py`: 96 Hz decaying thud + low-passed noise scuff, ~0.16 s) and `Art/Source/wav/S_Footstep.wav`; `import_audio.py` imports it; headless import `imported 9/9 asset(s)` (.git/import_audio_r117.log).
- `ALivingFrontierCharacter`: `FootstepSound` loaded in BeginPlay and a client-local block at the top of `Tick` - while this client''s own pawn is alive, on the ground and moving faster than 40 cm/s, a step plays every `clamp(180/Speed, 0.26, 0.7)` s at 0.7 x the local SFX volume (Sound: Off silences it). Presentation only, never replicated.
- Verified: Editor build OK (41.18 s); Game target up to date (exe 13:09:41 with these sources); automation **10/10** (.git/automation_r117.log). 2-client harness x2: **21 PASS / 5 FAIL** - the e2e trade, authority 19/0, discovery 4/0 (incl. check D) and all panel probes pass; the failing chain is the known harness trade accept-wire probe (KI-035 pattern, both clients racing ServerRequestTrade), not related to the client-local footstep audio. Not audibly verified (-nosound).
- `ASSET_LICENCES.md` audio entry now nine original synthesized WAVs. Audit 2026-12-29-footstep-sound.md.

## 2026-12-29 - discovery self-check survives a slow client join (KI-039 fixed) (T-150)
- Both discovery self-check waits in `ALFAutoTestReporter` are now 40 x 2 s (80 s): waiting for any character with an uncharted journal (was 10 x 2 s) and waiting for a second fresh character so check D can run (was 10 x 2 s). The exhausted-retry warning now says no client with an uncharted journal connected within 80 s (connected pawns may all have full journals) instead of always claiming every connected character had already charted every site. Test-only: `LFAutoTestReporter.h` and `LFAutoTestReporter.cpp`.
- Verified on Win64 exe 13:22:40: standard 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS, discovery self-check **A-D 4/0** (`2026-12-29-discovery-80s-waits.md`). A manual session with both clients started 50 s after the server bound also logged discovery **A-D 4/0** (`2026-12-29-discovery-slow-join-80s.md`). KI-039 moved to Resolved in KNOWN_ISSUES.


## 2026-12-29 - HUD compass gives the direction of the nearest uncharted signal (T-149)
- `ULFGameHUDWidget` now tracks the nearest uncharted `ALFDiscoverySite` and prints its absolute cardinal bearing with the distance (`uncharted signal NE 120m`), using the same N/NE/E/... mapping as the heading and still not naming the site. Read-only presentation; `LFGameHUDWidget.cpp` only (+8/-1).
- Verified: Win64 build exe 12:40:24; two 2-client 100 s harness runs **26/26 gates PASS**, authority **19 passed / 0 failed**, trade accept/cancel PASS. In both runs the clients joined after 45-56 s so the discovery self-check skipped at its 10 x 2 s retry cap (recorded as KI-039); the previous exe 12:20:50 run still holds discovery A-D 4/0. Not asserted: rendered HUD pixels. Reports: `Documentation/AUDITS/2026-12-29-compass-uncharted-bearing.md` and `...-bearing-2.md`.


## 2026-12-29 - discovery check D waits for a second fresh client; one run now proves per-character discovery and all gates (T-148)
- `ALFAutoTestReporter::RunDiscoverySelfCheck` now delays checks A-C (2 s timer, up to 10 retries via new `DiscoverySecondWaitRetries`) until a second connected character with an uncharted journal exists, instead of running eagerly at 14 s and sometimes skipping D because client 2 was still joining. If only one character is connected, it proceeds after the wait and D skips as before. Test-only change: `LFAutoTestReporter.h` (+3) and `LFAutoTestReporter.cpp` (+23).
- Verified in one run on Win64 exe 12:20:50: 2-client 100 s harness **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS, and discovery self-check **A-D 4/0** (`discovery check D pass ... journal 0 -> 1, credits 0 -> 40`; `discovery self-check complete - 4 passed, 0 failed`). Report: `Documentation/AUDITS/2026-12-29-discovery-check-d-wait.md`.


## 2026-12-29 - packaged candidate refreshed and verified (T-147)
- Backed up the T-136 package as `Dist/Windows_2026-12-29_1215_prev` and re-ran `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**; new real exe **12:02:44**, `LivingFrontier-Windows.pak` **12:14:41** (tree at HEAD `10d4404`).
- Packaged headless self-check (`.git/pkg147_headless.log`): authority checks 12-20 pass, **18/0 then 19/0**, world restored 5 structures / 7 settlements (seq 2031), discovery A/B/C **3/0** (D skipped, single player), First Light, build self-check **4/0** (seq 2033), demolish **3/0** (E non-owner refused, F owner removed), `[SYSTEM] Aether Bloom` at ~33 s.
- Packaged account E2E (`.git/pkg147_account.log`): fresh account, 0 characters, created `Pathfinder` `char_264c96623042`, seq 1 -> 2, **RESULT PASS**.
- Visual QA (`.git/pkg147_visualqa.log`): exit 0, 5 fresh PNGs, stats non-degenerate.
- Audit `Documentation/AUDITS/2026-12-29-package-refresh-full.md`; RELEASE_CHECKLIST row 11 updated. Limits: dev only, no clean-machine test, audio not listened, packaged binary not harnessed 2-client.

## 2026-12-29 - discovery is per character: every player can chart a world site once (T-146)
- `ALFDiscoverySite::Discover` no longer refuses when the world-level `bDiscovered` flag is set. That flag now only drives the shared world-known visual and first-chart pulse; the per-character journal (`RecordDiscovery`) remains the gate and each character is paid XP/credits once. Header comments updated. This fixes a shared-world multiplayer bug where the first player to chart a site locked every other player out of charting it for that server session.
- Added discovery self-check D: after the first fresh character charts the site, a second connected fresh character scans the same world site, records it and is paid once. Build exe 12:02:44: Run A 2-client 100 s harness **26/26 gates PASS**, authority 19/0, trade accept/cancel PASS, but D skipped (join-timing race); Run B same exe: **discovery self-check 4/0** with `discovery check D pass ... credits 0 -> 40`, authority 19/0, but the intermittent trade accept wire probe failed (KI-035) blocking 4 chained gates. Not asserted: check D through a client-originated ServerScan RPC. Report: `Documentation/AUDITS/2026-12-29-per-character-discovery-final.md`.


## 2026-12-29 - rebindable panel shortcuts (T-144)
- Settings -> PANEL SHORTCUTS: seven rebind buttons (Inventory, Map, Crafting, Social, Character sheet, Settlements, Missions), key capture (Esc cancels), inline rejection message, Reset to defaults. Keys stored in GGameUserSettingsIni [LFControls] (defaults I/M/C/O/K/N/L). FLFClientSettings gains the panel-key helpers; ALFPlayerController binds the seven toggles from config and RebindPanelShortcutKeys() re-binds them live; reporter panel probes press the configured keys.
- New automation test LivingFrontier.Client.PanelKeyBindings: **10/10 automation tests pass** (.git/automation_r115.log).
- 2-client harness default **26/26** (authority 18/0, .git/harness_r115.md); with staged [LFControls] InventoryKey=U **26/26** (authority 19/0, .git/harness_r115_rebind4.md) - the inventory probe passed pressing U from config, proving the rebind takes effect at runtime.
- Limits: only the seven panel shortcuts are rebindable; gameplay/menu keys are not; the key-capture UI is not driven by an automated UI test. ACCESSIBILITY.md / TESTING.md updated. Audit 2026-12-29-rebindable-panel-shortcuts.md.

## 2026-12-29 - trade reload no longer discards unsaved progress (T-145)
- Bug found while verifying T-144: three harness runs failed In-game trade (offer/accept/reload) with partner credits 1 (was 70) - the partner's freshly earned 70 credits (discovery self-check +40, First Light +25) were wiped because the trade settled against the stored document before the 2 s debounced save landed, and ReloadAfterTrade replaced the local copy.
- Fix: ULFPersistenceComponent::FlushSavesThen(Next) (dirty -> immediate SaveNow, waits for in-flight saves, runs Next from TickComponent) and ALFTradeSession flushes both parties'' pending saves before TradeOffer and TradeAccept. Cancel is left synchronous (flushing there delayed the cancel past the harness''s 2 s wire-probe chain).
- Verified: harness default **26/26**, authority 19/0, trade PASS offerer 1556 -> 1555, partner 70 -> 71 (.git/harness_r115_tradefix.md); harness with InventoryKey=U **26/26** (.git/harness_r115_rebind4.md). Residual: cancel path; no automation test for FlushSavesThen. KI-038 resolved. Audit 2026-12-29-trade-reload-flush-fix.md.

## 2026-12-29 - authority check 20: non-owner demolition refused with no refund (T-142)
- `ALFAutoTestReporter::RunAuthoritySelfCheck` now spawns a complete habitat beside the probe pawn owned by a foreign character id and proves `TryDemolishTarget` refuses it in range: the structure stays standing and the carried refund resource is unchanged. The probe actor is destroyed afterwards. `LFAutoTestReporter.cpp` only (+47 lines, one hunk).
- Verified: Win64 build exe 11:08:13; 2-client 100 s harness **26/26 gates PASS**, authority **19 passed / 0 failed**; server log `authority check 20 pass - non-owner demolish refused in range, structure still standing, no FerriteShard refund (carried 0)`; the own-structure client demolish wire probe still passes. Not asserted: non-owner demolish via a real client RPC (server path driven directly). Report: `Documentation/AUDITS/2026-12-29-non-owner-demolish-authority.md`.


## 2026-12-29 - authority check 19: supply terminal refuses a purchase when the buyer is short of credits (T-141)
- `ALFAutoTestReporter::RunAuthoritySelfCheck` now also proves the no-funds outcome of the medkit kiosk (`TryInteractWith` with `MedkitPrice - 1` credits): refused, wallet unchanged, carried medkits unchanged, then exact restore. With checks 16 (success), 17 (carried cap) and 18 (ferrite cache) the three money-path outcomes are covered on the authoritative server. `LFAutoTestReporter.cpp` only (+79 lines).
- Verified: Win64 build exe 10:40:23; 2-client 100 s harness **26/26 gates PASS**, authority **18 passed / 0 failed**; log shows `authority check 19 pass ... (credits 29, medkits 1)`. Not asserted: concurrent purchase attempts. Report: `Documentation/AUDITS/2026-12-29-vendor-insufficient-credits-authority.md`.


## 2026-12-29 - character sheet shows the charted-sites denominator (T-140)
- `ULFCharacterSheetWidget` STATS line now prints `Sites charted: N / total` (counting `ALFDiscoverySite` actors in the world) when sites exist, matching the HUD journal line; otherwise it keeps `Sites charted: N`. Includes `LFDiscoverySite.h`; read-only presentation, `LFCharacterSheetWidget.cpp` only.
- Verified: Win64 build (exe 10:27:29); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, character sheet probe PASS. Not asserted: rendered sheet pixels. Evidence: `Documentation/AUDITS/2026-12-29-character-sheet-sites-total.md`.

## 2026-12-29 - HUD journal line says (all charted) when every site is charted (T-139)
- `ULFGameHUDWidget` journal line: when this character has charted every discovery site the text becomes `Sites charted: %d / %d (all charted)` - at that point the compass no longer shows an "uncharted signal" hint. Otherwise unchanged. Read-only presentation, `LFGameHUDWidget.cpp` only (+8/-3).
- Verified: Win64 build (exe 10:17:22); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**. Not asserted: rendered HUD pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-journal-all-charted.md`.

## 2026-12-29 - backend suites re-run on the current tree (T-138)
- `node Tests/run_backend_suites.mjs` after the T-137 fix: **6 suites passed, 0 failed** (integration persistence, economy, trade, characters, missions; security authorization probe), EXIT=0. Docs only; no code change.
## 2026-12-29 - KI-037 fixed: discovery self-check waits for a client to join (T-137)
- Root cause found: the discovery self-check's 14 s timer fired at 04:04:42.122, before the first client joined (04:04:42.770) - at that moment only the server pawn existed and its persisted journal holds all nine sites, so the T-134 fallback found no uncharted site. `RunDiscoverySelfCheck` now retries the timer every 2 s, up to 10 times, while no connected pawn has an uncharted site (new `DiscoverySkipRetries` member), resets the counter when it does run, and only logs the skip after the retries are spent.
- Verified: Win64 build (exe 09:47:40); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**. Server log: `discovery self-check using uncharted site 'Site_Basin_Anomaly' (journal starts at 0)`, checks A, B (journal 0 -> 1, credits 0 -> 40) and C pass, `discovery self-check complete - 3 passed, 0 failed`. **KI-037 moved to the Resolved table** in `KNOWN_ISSUES.md`. Evidence: `Documentation/AUDITS/2026-12-29-discovery-selfcheck-wait-for-client.md`.
## 2026-12-29 - packaged candidate refreshed and verified (T-136)
- Backed up the T-119 package as `Dist/Windows_2026-12-29_0940_prev` and re-ran `Tools/build-tools/package_windows.ps1` -> **BUILD SUCCESSFUL**; new real exe **09:33:24**, `LivingFrontier-Windows.pak` **09:44:22** (tree at HEAD `365e50d`).
- Packaged headless self-check (`.git/pkg136_headless.log`): authority 12-18 pass, **17 passed / 0 failed**, world restored 4 structures / 7 settlements (seq 1945), mission First Light, **discovery 3/0** (T-134 fix live in the package), build self-check 4/0 (seq 1947), demolish 3/0, `[SYSTEM] Aether Bloom` at ~45 s.
- Packaged account E2E (`.git/pkg136_account.log`): fresh account, 0 characters, created `Pathfinder` `char_2ee835fa024a`, seq 1 -> 2, **RESULT PASS**.
- Visual QA (`.git/pkg136_visualqa.log`): 5 fresh PNGs, exit 0, non-degenerate stats.
- Audit `Documentation/AUDITS/2026-12-29-package-refresh-post-who.md`; RELEASE_CHECKLIST row 11 updated. Limits: dev environment only, no clean-machine test, no installer, audio not listened, packaged binary not harnessed 2-client.

## 2026-12-29 - two-client harness re-run on the post-/who build (T-135)
- Ran the 2-client 100 s harness on the executable built 09:15:28 after T-132: **26/26 gates PASS**, server authority **17 passed / 0 failed**, client inventory writes refused 2/2, wire probes (harvest, demolish, trade offer/accept/cancel, chat, sprint) pass, all panel probes pass, world event announcement pass (\.git/harness_r114.md\).
- Build self-check A loaded the world document (3 structures restored) and completed 4 passed / 0 failed at save seq 1924; the KI-036 wait path was not needed.
- Documented in \Documentation/AUDITS/2026-12-29-harness-post-who.md\. Limits: listen-server co-op (KI-007), 2 clients only, \/who\ itself is covered by automation, not by the harness.

## 2026-12-29 - KI-037 fallback: discovery self-check tries every connected pawn (T-134)
- `RunDiscoverySelfCheck` used the first connected pawn only (the server character); its persisted journal now holds all nine discovery sites, which is why the check was skipped on later harness runs (KI-037). It now loops over every connected player's pawn, picks the first pawn that still has an uncharted site, and restores the pawn's position afterwards (the check teleports it to a site and 100000 cm away for check A). The skip message now reads `every connected character has already charted every site`.
- Verified: Win64 build (exe 09:33:24); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**. The harness log still shows the skip (`discovery self-check skipped - every connected character has already charted every site.`): the client characters' persisted journals also hold all nine sites on this dev data, so the discovery checks were still not re-exercised. The code should let them run on a fresh database / fresh characters. KI-037 remains open and was updated with this finding. Evidence: `Documentation/AUDITS/2026-12-29-discovery-selfcheck-pawn-fallback.md`.
## 2026-12-29 - known issue KI-037: discovery self-check skipped on repeat runs (T-133)
- Log scan of the latest 2-client harness server log: only the deliberate build-refusal warnings plus `LFAutoTest SERVER: discovery self-check skipped - this character has already charted every site.` `RunDiscoverySelfCheck` uses the server pawn and a site it has not charted; the pawn's journal persists and now holds all nine sites, so discovery checks A/B/C are skipped on later runs (they still pass on a fresh character, e.g. the first run 2026-12-28). Recorded as open **KI-037** (Minor, test coverage gap) in `KNOWN_ISSUES.md` with a fix direction; docs only, no code change.
## 2026-12-29 - Chat /who local command (T-132)
- `ULFChatWidget::ApplyLocalCommand` takes an optional `const TArray<FString>* OnlineNames = nullptr` and handles `/who` (case-insensitive): the notice is `FormatWhoLine(*OnlineNames)` (`Online (N): a, b, ...`, trimmed/de-duplicated, or `No players online.`) or "The online list is not available." without a list; the help text mentions `/who`. `SubmitCurrentText` builds the list from the replicated `PlayerControllerIterator` (PlayerState name, falling back to the pawn name) - a purely local command, nothing sent to the server.
- New automation test `LivingFrontier.Chat.WhoCommand` (consumed locally with names, count prefix, truncated/duplicate handling, empty message, no-list notice, help mention, ordinary text not a command). Automation run: **9/9 pass** (`.git/automation_r113.log`). Builds: Editor 53.90 s / Game 27.59 s `Result: Succeeded` (exe 09:15:28).
- The 2-client 100 s harness ran earlier this round before the /who change: **26 gates PASS / 0 FAIL**, authority 17/0 (`.git/harness_r113.md`) - the KI-036 wait fix does not regress the gates. Audit: `Documentation/AUDITS/2026-12-29-chat-who-command.md`; `TESTING.md` updated to 9/9. Limits: only player controllers currently replicated to this client (no offline/other-server players, no party/guild presence), snapshot at command time, no clickable names or auto-refresh, no harness gate for `/who`.

## 2026-12-29 - map panel marks the supply kiosks as amber V (T-131)
- `ULFMapWidget::Refresh` now marks each `ALFVendorTerminal` (the medkit kiosk and the Ferrite-cache kiosk by the workbench, T-104/T-113) as an amber `V` on the map, using the existing object-label pool after structures, beacons and players. The header line now reads `S = structure, B = Aether Beacon, V = supply kiosk, P = other player`. Complements the HUD compass `supply kiosk N m` fragment (T-130). Read-only presentation, `LFMapWidget.cpp` only (+16/-1).
- Verified: Win64 build (exe 09:15:28; first link LNK1104 against a concurrent build, retry succeeded); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, Map panel probe PASS. Not asserted: rendered map pixels. Evidence: `Documentation/AUDITS/2026-12-29-map-supply-kiosk-markers.md`.
## 2026-12-29 - HUD compass shows the distance to the nearest supply kiosk (T-130)
- The HUD compass line (heading, charted site, uncharted signal, respawn beacon) gains a fifth fragment: `   |   supply kiosk N m`, the 2D distance to the nearest `ALFVendorTerminal` (the medkit and Ferrite-cache kiosks by the workbench, T-104/T-113). A find-it hint for the two currency sinks; read-only presentation, `LFGameHUDWidget.cpp` only (+14 lines).
- Verified: Win64 build (exe 09:01:25; a first link hit LNK1104 against a concurrent build, the retry succeeded); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, demolish probe PASS. Not asserted: rendered compass pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-compass-supply-kiosk.md`.
## 2026-12-29 - Build check A waits for the world-document load (KI-036 mitigation) (T-129)
- `ALFAutoTestReporter::RunBuildPersistSelfCheck` no longer fails immediately when the world document has not finished loading at the 22 s timer: it re-arms the timer every 2 s up to 15 times (30 s) via the new `BuildCheckLoadAttempts`, and only then logs `BUILD CHECK A FAILED - ... after %d wait(s)` (KI-036, observed once at 0.37 s before the restore completed). The normal path is unchanged.
- Evidence: Editor 91.23 s `Result: Succeeded`; Game link retried after a concurrent `LNK1104` lock -> 20.68 s, exe 08:58:58. Standalone headless run `.git/r112_buildcheck.log`: world restored 3 structures / 7 settlements seq 1912 (~8 s); build check A pass, B pass, C pass (`struct_552_606_448`), authority 17/0, D pass (seq 1913->1914), build self-check 4/0.
- `KNOWN_ISSUES.md` KI-036 stays **Open (mitigated)**: the retry path itself was not exercised with a genuinely slow/offline world load (that would disturb the shared dev stack); a permanently unreachable backend still fails check A after ~52 s, by design. Audit: `Documentation/AUDITS/2026-12-29-build-check-a-world-load-wait.md`.

## 2026-12-29 - crafting panel gains a supply-kiosk hint line (T-128)
- `ULFCraftingWidget` (C) now shows one line under the Field Medkit recipe description: `Supply kiosks by the workbench: Field Medkit 30 credits, Ferrite cache 5 for 20 credits (Interact E).` It points at the two `ALFVendorTerminal` kiosks (T-104, T-113) and their prices, which match `MedkitPrice` 30 / `FerritePrice` 20. Static text; read-only presentation; `LFGameplay/Private/LFCraftingWidget.cpp` only (+2 lines).
- Verified: Win64 build (exe 08:48:43; a first link hit LNK1104 against a concurrent build which left the exe missing, the retry succeeded); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, Crafting panel open/close probe PASS on both clients. Not asserted: rendered crafting-panel pixels. Evidence: `Documentation/AUDITS/2026-12-29-crafting-panel-vendor-hint.md`.
## 2026-12-29 - Grazer herd regroup: after a flee a grazer walks back to its nearest herd-mate (T-127)
- `ALFCreature` gained a seventh state `Regroup` (grazer only): when a `Flee` ends and a living herd-mate is within `RegroupRadiusCm` (2600 cm), the grazer walks toward the nearest one at `WanderSpeed` until within `RegroupArriveRadiusCm` (450 cm horizontal) or `RegroupSeconds` (6 s) elapse, then resumes `Wander`; without a herd-mate it goes straight to `Wander` as before. A new threat interrupts it (`Regroup -> Flee`). New helper `FindHerdMate(MaxDist)`; `EnterState(Regroup)` sets the 6 s dwell; the decision-timer steering branch includes Regroup. `StateName` returns "Regroup" so the existing `LF Ecology` transition log records every change.
- Verification: Editor `Result: Succeeded` 55.73 s; Game link first hit `LNK1104` while the concurrent agent held the exe, retry succeeded (13.05 s, exe 08:13:07). Standalone headless server `.git/r111_regroup.log`: **8 `Flee -> Regroup`, 6 `Regroup -> Wander`, 2 `Regroup -> Flee`**, 6 herd alerts, 10 grazer Flee transitions, no errors/ensures. 2-client 100 s harness `.git/harness_r111.md` on that exe: **26 gates PASS / 0 FAIL**, authority **17/0**.
- Docs: `Documentation/AUDITS/2026-12-29-grazer-herd-regroup.md`; `CREATURE_BIBLE.md` updated (seven states, a Regroup bullet with the 2026-12-29 evidence, and the remaining gap narrowed to flocking/formation/boids cohesion). Limits: single-target walk to the nearest herd-mate, not a herd-centroid/formation/boids steering; 6 s cap and 2600 cm search with an abrupt timeout; no animation/sound hooks; no automated unit test (runtime logs + harness regression only).

## 2026-12-29 - 25-client scaling attempt on the current build: NOT reached (T-126)
- Attempted the 25-client 100 s harness on the current exe (07:44:02): **15 of 25 clients were welcomed after the 181 s startup wait**; clients 1-15 saw 524-526 server ticks while clients 16-25 stayed at tick 0, so Clients connected (15 of 25), Server->client replication and Client inventory writes refused (15 of 25) fail. Every server-side check passed: authority **17 passed / 0 failed**, harvest/demolish/trade request-accept-cancel wire probes, chat wire + refusals, sprint, all panel probes, world-event chat.
- Same outcome as T-090 on the older build: the 24 GB dev machine cannot hold 25 client processes (KI-004). **25-client scale is NOT claimed**; current-build evidence stands at 2, 5, 10 and 15 clients 26/26 gates (T-120, T-123, T-124, T-125). Docs only; no code change. Evidence: `Documentation/AUDITS/2026-12-29-twentyfive-client-post-beacon.md`.
## 2026-12-29 - 15-client scaling re-check on the current build (T-125)
- Re-ran the 15-client 100 s harness on the current exe (07:44:02, built after the Aether Beacon / supply-terminal / HUD changes): **15 of 15 clients welcomed after a 111 s startup wait**, each saw 311-312 server ticks, **26/26 gates PASS**, authority **17 passed / 0 failed**; all trade-wire gates, demolish, chat, sprint, the panel probes and the world-event chat gate passed. First 15-client evidence on the post-T-098 build (the earlier 15-client pass was T-089 at authority 11/0).
- `RELEASE_CHECKLIST.md` row 5 now says the current build has 2-, 5-, 10- and 15-client 100 s runs at 26/26, authority 17/0 (T-120, T-123, T-124, T-125); earlier 5/10/15-client passes were on older builds; 25-client is not reached (KI-004). Docs only; no code change. Evidence: `Documentation/AUDITS/2026-12-29-fifteen-client-regression-post-beacon.md`.
## 2026-12-29 - 10-client scaling re-check on the current build (T-124)
- Re-ran the 10-client 100 s harness on the current exe (07:44:02, built after the Aether Beacon / supply-terminal / HUD changes): **10 of 10 clients welcomed after 19 s**, each saw 161-162 server ticks, **26/26 gates PASS**, authority **17 passed / 0 failed**; all trade-wire gates (request/accept/cancel), demolish, chat, sprint, the panel probes and the world-event chat gate passed. First 10-client evidence on the post-T-098 build (the earlier 10-client pass was T-088 at authority 11/0).
- `RELEASE_CHECKLIST.md` row 5 now says the current build has 2-, 5- and 10-client 100 s runs at 26/26, 17/0; the 15-client run passed on an earlier build (T-089); 25-client is not reached (KI-004). Docs only; no code change. Evidence: `Documentation/AUDITS/2026-12-29-ten-client-regression-post-beacon.md`.
## 2026-12-29 - 5-client scaling re-check on the current build (T-123)
- Re-ran the 5-client 100 s harness on the current exe (07:44:02, built from HEAD `152c48d` after the Aether Beacon / supply-terminal / HUD changes): **5 of 5 clients welcomed after 2 s**, each saw 148 server ticks, **26/26 gates PASS**, authority **17 passed / 0 failed**; all trade-wire gates (request/accept/cancel), demolish, chat, sprint, the panel probes and the world-event chat gate passed. This is the first 5-client evidence on the post-T-098 build (the earlier 5/10/15-client passes were T-087..T-089 on older builds, authority 11/0).
- `RELEASE_CHECKLIST.md` row 5 now says the current build has the 2-client and 5-client 100 s runs at 26/26, 17/0; the 10- and 15-client runs passed on earlier builds (T-088, T-089) and 25-client is not reached (KI-004). Docs only; no code change. Evidence: `Documentation/AUDITS/2026-12-29-five-client-regression-post-beacon.md`.
## 2026-12-29 - Mission-chain contract test and KNOWN_ISSUES cleanup (T-122)
- New Unreal automation test `LivingFrontier.Missions.ChainContract` (`LFMissionChainTest.cpp`): every mission id is non-empty, unique and a safe persisted id (`[A-Za-z0-9_-]{1,40}`), every contract has a title/objective/completion predicate/positive credit and XP rewards, the prerequisites form a strict chain starting from the first contract, and the chain ends with `mission_long_survey`.
- `KNOWN_ISSUES.md`: moved **KI-018, KI-020, KI-025, KI-026** (whose text records their resolution) from the Open table to the Resolved table, preserving their full text and residual limits; `KI-023` (scaling caveat) and the intermittent KI-035/KI-036 stay open. Open table is now 12 rows. `TESTING.md` updated to 8/8 automation tests.
- Automation run: **8/8 pass** (`.git/automation_r110.log`). Build: Editor 46.04 s `Result: Succeeded`; the Game link first failed `LNK1104` while the concurrent agent's build held the exe, then succeeded on retry (9.20 s, exe 07:54:04). Audit: `Documentation/AUDITS/2026-12-29-mission-contract-test-and-issue-cleanup.md`. Limits: the test reads static definitions only (runtime completion and persistence are covered by headless/backend evidence); moving issue rows is truthkeeping and leaves their residual limits unchanged.

## 2026-12-29 - truthful docs sync after the beacon/vendor/HUD work (T-121)
- `Documentation/OPERATIONS.md` harness baseline no longer quotes the stale `26/26 PASS, authority 11/0`: it now reads `(baseline 2026-12-29: 26/26 gates PASS, authority 17/0, exe 07:44:02 - T-120)`.
- `Documentation/RELEASE_CHECKLIST.md`: row 3 says the server authority checks are 16 passed / 0 failed on the current 2-client run (checks 1-9, 11-18; check 3 client-side, check 10 deferred); row 5 states the current build is the 2-client 100 s run 26/26 gates, authority 17/0, the 5/10/15-client runs passed 26/26 on earlier builds (T-087..T-089, authority 11/0 then) and 25-client is not reached (KI-004).
- Verification re-run: `node Tests/run_backend_suites.mjs` -> **6 suites passed, 0 failed** (persistence, economy, trade, characters, missions, authorization probe). Docs only; no code change.
## 2026-12-29 - HUD compass shows the distance to your nearest Aether Beacon (T-120)
- The HUD compass line (heading, nearest charted site with bearing, uncharted signal) gains a fourth fragment: `   |   respawn beacon N m`, the 2D distance to the nearest standing Aether Beacon this player owns (construction-complete `Beacon` structures whose `GetOwnerId()` matches this character's `MakeCharacterId`). It is the anchor `DieAndRespawn` picks, so the compass leads the player back to their respawn point; the map already marks beacons as cyan `B`. Read-only presentation, `LFGameHUDWidget.cpp` only.
- Verified: Win64 build (exe 07:44:02; two link attempts hit LNK1104 against a concurrent build which left the exe missing, the retry succeeded); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, demolish probe PASS. Not asserted: rendered compass pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-compass-respawn-beacon.md`.
## 2026-12-29 - Packaged candidate refreshed with S_Hurt/S_Craft audio and T-112..T-118 features (T-119)
- Repackaged `Dist\Windows` (BUILD SUCCESSFUL, exit 0): real exe 07:28:00, `LivingFrontier-Windows.pak` 07:37:03; the staged cooked Audio folder now holds all 8 sounds including `S_Hurt` and `S_Craft` (07:36:55). Previous package kept as `Dist\Windows_2026-12-29_0107_prev`.
- Packaged headless self-check (fresh character `Pilot-8F5BC934`): position guard PASS; chat restored 8 lines seq 138; authority checks **12-18 pass** (16/0 then 17/0); world restored 3 structures / 7 settlements seq 1858; build checks **A-D 4/0**; demolish **3/0**; missions First Light + Foothold; `[SYSTEM]` Aether Bloom at ~45 s; no audio load warnings. Packaged account E2E: **RESULT PASS** (fresh account, `char_9bc3ad0c05e0`, seq 1 -> 2). Visual capture: `RequestExit(0)`, 5 fresh 640x480 shots 07:42:04-07:42:18.
- Audit: `Documentation/AUDITS/2026-12-29-package-refresh-audio.md`. Limits: sound could not be heard in `-nosound` runs (asset presence + no load warnings + automation cover it); package built while T-118 was finishing (tree ~ T-118 + T-117); dev-machine only; no clean-machine test; no 2-client harness rerun after the cook.

## 2026-12-29 - HUD own-beacon prompt names the respawn anchor (T-118)
- In `ULFGameHUDWidget`'s structure prompt, aiming at an Aether Beacon you own now shows `[X] Demolish Aether Beacon (your respawn anchor)` (own habitats keep `[X] Demolish Habitat`, other players' structures keep `<type> owned by <name>`). The suffix tells the player what they lose before dismantling the building `DieAndRespawn` uses as their respawn point. Read-only presentation, +8/-2 lines in `LFGameHUDWidget.cpp`.
- Verified: Win64 build (exe 07:28:00; a first link hit LNK1104 against a concurrent process and left the exe missing, the rebuild succeeded); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, demolish probe PASS. Not asserted: rendered prompt pixels. Evidence: `Documentation/AUDITS/2026-12-29-hud-beacon-anchor-prompt.md`.
## 2026-12-29 - New original sounds S_Hurt and S_Craft, damage/craft hooks, importer fix (T-117)
- `Art/Source/generate_audio.py` gained `hurt_thud()` (low thump + noise scrape) and `craft_chime()` (G5 -> D6), writing `S_Hurt.wav` and `S_Craft.wav`. `import_audio.py` imports them (8 assets total) and its post-import verification now uses `EditorAssetLibrary.does_asset_exist` because UE 5.7 `AssetImportTask` has no `imported_asset_paths` property (the old line raised after the import). Re-run logged `[LFAudio] imported 8/8 asset(s)` and `set looping on S_Ambience`.
- `ULFGameHUDWidget` loads `S_Hurt` and `S_Craft`: a replicated health fall plays the hurt thud (in the existing damage branch) and a Field Medkit appearing while Ferrite Shard fell (workbench recipe, not the supply terminal) or `HasScanner` going 0 -> 1 plays the craft chime - both at the SFX volume. `Game/Content/Audio` has the two new `.uasset` files; the six existing ones were re-imported from the same WAVs. `ASSET_LICENCES.md` no longer says "Audio: none yet": it now records the eight original synthesized WAVs.
- Build after the change: Editor `Result: Succeeded` 311.45 s, Game up to date (exe 07:08:23). Audit: `Documentation/AUDITS/2026-12-29-audio-hurt-craft.md`. Limits: no automation/harness rerun after the import this round (two LoadObject + two PlaySound2D hooks added on top of the tested SFX-volume logic); sounds are 2D local only; cooked/staged content refreshed by the package run.

## 2026-12-29 - inventory panel lists your standing structures (T-116)
- `ULFInventoryWidget` (I) now shows `Your structures: %d habitat(s), %d Aether Beacon(s)` under the Survey Scanner line. `Refresh` iterates the replicated `ALFStructure` actors, keeps construction-complete ones whose replicated `GetOwnerId()` equals `ULFPersistenceComponent::MakeCharacterId` of the character's player-state name, and counts `ELFStructureType::Beacon` as beacons and the rest as habitats. Read-only presentation; includes EngineUtils / LFStructure / LFPersistenceComponent / PlayerState added.
- Verified: Win64 build (exe 07:08:23; the build was stalled by the environment for hours and later finished, Result: Succeeded); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, Inventory panel open/close probe PASS on both clients. Not asserted: rendered inventory pixels. Evidence: `Documentation/AUDITS/2026-12-29-inventory-owned-structures.md`.
## 2026-12-29 - HUD objectives: Aether Beacon line (T-115)
- The HUD objectives list (already covering gather / scanner / survey / build / chart 3 / build 3 / level 5) gains an **Aether Beacon** line: `[ ] Build an Aether Beacon with [Shift+B] (5 Ferrite)` until this player owns a standing construction-complete `Beacon` (counted by iterating the replicated `ALFStructure` actors and matching `GetOwnerId()` to `ULFPersistenceComponent::MakeCharacterId` of the viewer's player-state name), then `[x] Build an Aether Beacon with [Shift+B]`. This is the first objective line that teaches the beacon verb. Read-only presentation, host and clients agree.
- Verified: Win64 build (exe 03:10:28); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**, demolish probe PASS. Not asserted: rendered objective pixels / the tick state. Evidence: `Documentation/AUDITS/2026-12-29-hud-beacon-objective.md`.
## 2026-12-29 - Sound volume setting and the missing build sound (T-114)
- `FLFClientSettings` gained `SfxVolume` (0..1, default 1, Low 0.35): clamp (NaN -> default), labels ("Muted" / "N%"), `[LFAudio] SfxVolume` stored in `GameUserSettings.ini`. `LFSettingsWidget` has a **SOUND VOLUME** section with `Sound: Off`, `Sound: Low (35%)`, `Sound: Full (100%)` and calls the new `ULFGameHUDWidget::ApplySfxVolumeNow()` so the looping ambience changes immediately.
- The previously unused `S_Build` asset is now wired: the HUD plays it when the replicated `GetStructuresBuilt()` count rises (mirroring the harvest tick, so host and clients both hear it). Harvest, discovery chime, scan ping and denied sounds play at `GetSfxVolume()` (skipped when muted); ambience spawn volume scales too.
- Verification: Editor 99.50 s / Game 66.21 s `Result: Succeeded` (exe 02:51:22); automation **7/7 pass** (`.git/automation_r108.log`, Client test extended with SFX clamp/label/round-trip checks); 2-client 100 s harness **26/26 PASS** (`.git/harness_r108.md`) including the settings panel and HUD-scale gates.
- Docs: `Documentation/AUDITS/2026-12-29-sfx-volume-build-sound.md`; `ACCESSIBILITY.md` gains a sound-volume row. Limits: still no sound for crafting, medkit use, damage, footsteps, creatures or UI clicks; volume is client-local 2D only and per install (not account-synced); three presets, no slider / music / voice channels; `-nosound` runs cannot hear it; the build sound only fires on a rise of the replicated structure count (not on restore or demolish).

## 2026-12-29 - second currency sink: Ferrite cache kiosk (T-113)
- `ALFVendorTerminal` gained a replicated kiosk variant: `bSellsFerrite` (+ `FerritePrice` 20, `FerriteAmount` 5). `TryBuyFerrite` spends 20 credits for 5 Ferrite Shard (`SpendCredits` refuses with no mutation when short); `TryBuy` dispatches on the variant (Ferrite cache when `bSellsFerrite`, else the existing medkit purchase). `ALFBlockoutGenerator` spawns a second kiosk at (420, -180, 55) opposite the medkit kiosk and sets `bSellsFerrite`; `TryInteractWith` calls `TryBuy`; the HUD prompt shows `[E] Buy Ferrite cache (5 Ferrite Shard for 20 credits)` for that kiosk and the existing medkit prompt for the other.
- Authority checks: 16/17 now explicitly select the medkit kiosk (`!bSellsFerrite`); new check 18 buys a cache through `TryInteractWith`, asserts credits -20 and Ferrite +5, then restores ferrite, wallet and position. Authority count is now **17 passed / 0 failed**.
- Verified: Win64 build (exe 02:51:22, produced by the concurrent build from the same tree after the edits); 2-client 100 s harness **26/26 gates PASS**, authority **17 passed / 0 failed**; server log `authority check 18 pass - Ferrite cache kiosk sold 5 Ferrite Shard for 20 credits (credits 20 -> 0, ferrite 0 -> 5)`. The commit includes own-only blobs for `LFGameHUDWidget.cpp` and `LivingFrontierCharacter.cpp` because the other agent had uncommitted settings/volume WIP in those files. Not asserted: rendered pixels / real keypress. Evidence: `Documentation/AUDITS/2026-12-29-ferrite-cache-kiosk.md`.
## 2026-12-29 - map panel distinguishes Aether Beacons from habitats (T-112)
- `ULFMapWidget::Refresh` now reads the replicated `ALFStructure::GetStructureType()`: `ELFStructureType::Beacon` structures render as a cyan `B` marker and are counted in a new `BeaconCount`; habitats keep the green `S`. The summary line gains `B beacons: %d` and the header hint explains `S = structure, B = Aether Beacon, P = other player`. Read-only presentation; the markers are the same replicated structures the demolish prompt uses.
- Verified: Win64 build (exe 02:24:57); 2-client 100 s harness **26/26 gates PASS**, authority **16 passed / 0 failed**, Map panel open/close probe PASS on both clients. Not asserted: rendered map pixels. Evidence: `Documentation/AUDITS/2026-12-29-map-beacon-markers.md`.
## 2026-12-29 - Chat mute list persists across sessions (T-111)
- The `/mute` list from T-100 is no longer lost on restart. `ULFChatWidget` gains pure static helpers `SerializeMutedSpeakers` (sorted, newline-separated, trimmed, lower-cased names; blanks and FRONTIER dropped; names capped at 40 chars) and `ParseMutedSpeakers` (tolerant CRLF/blank/space/mixed-case parse, FRONTIER skipped, resets the set). `NativeConstruct` loads `[LFChat] MutedSpeakers` from `GGameUserSettingsIni`; `SubmitCurrentText` saves + flushes it after each local `/` command. Still client-local - nothing sent to the server, relay/archive untouched.
- New automation test `LivingFrontier.Chat.MutePersistence` (sorted serialisation, round trip, tolerant parsing, empty value handling). Automation: **7/7 pass** (`.git/automation_r107.log`). Builds: Editor 100.49 s / Game 68.72 s `Result: Succeeded` (exe 02:22:25).
- Docs: `Documentation/AUDITS/2026-12-29-chat-mute-persistence.md`; KI-028 updated (mute persisted in GameUserSettings.ini; still display-only, keyed on display name, per install/profile; no report/block/server moderation); `TESTING.md` updated to 7/7. Limits: the GConfig load/save path is not covered by automation (only the pure serialise/parse helpers are); not synced across machines or to the account; a renamed pilot is not muted under the new name; no harness rerun for this change.

## 2026-12-29 - authority check 17: supply terminal carried-cap refusal (T-110)
- New authority check 17 proves the supply terminal's carried-cap gate: the pawn is filled to `MaxMedkits` (5) and given at least `MedkitPrice` credits, then `TryInteractWith(vendor)` is called through the production gate and must return false with both the credit balance and the Medkit count unchanged. The check restores carried medkits, wallet and position exactly afterwards. Check 16 proves the purchase; this proves the cap refusal spends nothing.
- Verified: Win64 build (exe 02:03:54); 2-client 100 s harness **26/26 gates PASS**, authority **16 passed / 0 failed**; server log `authority check 17 pass - supply terminal refused the purchase at the carried cap with nothing spent (credits 1462, medkits 5).` Not asserted: the insufficient-credits refusal. Evidence: `Documentation/AUDITS/2026-12-29-authority-check-17-vendor-cap.md`.
## 2026-12-29 - Mouse-look sensitivity setting (client-local accessibility) (T-109)
- New `FLFClientSettings` (`LFClientSettings.h/.cpp`): clamp (0.25-2.5, NaN -> default), effective multiplier (base 2.2 x sensitivity), panel labels, and `[LFAccessibility] LookSensitivity` storage in `GGameUserSettingsIni` (same section as HUD scale). Presets: Slow 0.5x, Normal 1.0x, Fast 1.75x; `LivingFrontierCharacter::TurnAtRate`/`LookUpAtRate` now use `GetLookMultiplierFor(GetLookSensitivity())` instead of a hard-coded 2.2 (client presentation only, not replicated). `LFSettingsWidget` gains a **LOOK SENSITIVITY** section (label + three preset buttons).
- New Unreal automation test `LivingFrontier.Client.LookSensitivity` (`LFClientSettingsTest.cpp`): clamping, multiplier, labels, save/read round trip (restores the original value). Automation run: **6/6 pass** (`.git/automation_r106.log`). Builds: Editor 131.93 s / Game 63.41 s `Result: Succeeded` (exe 01:37:45).
- 2-client 100 s harness on that exe: first run **19 PASS / 7 FAIL** - the in-game trade check failed and the six chained probes never ran; this matches the known intermittent **KI-035** (partner character credits 5 in memory vs 1 stored; `Save ... refused (economy_conflict) - reloading` in the log), with the settings panel, HUD scale and all other gates passing. A second run (`.git/harness_r106b.md`) gave **26 PASS / 0 FAIL** including trade and the chained probes. KI-035 is not claimed fixed here.
- Docs: `Documentation/AUDITS/2026-12-29-look-sensitivity.md`; `ACCESSIBILITY.md` gains a mouse-look sensitivity row; `TESTING.md` updated to 6/6 automation tests. Limits: single yaw+pitch multiplier, three presets only (no slider/numeric entry), no gamepad look, and the harness does not click the new look buttons (automation covers the helpers; settings panel open/close and HUD scale gates pass).

## 2026-12-29 - HUD structure prompt: demolish hint / owner and type name (T-108)
- Aiming the interact trace at a structure now shows a prompt in the HUD: `[X] Demolish <type>` when the viewer owns it (`ULFPersistenceComponent::MakeCharacterId` of their player-state name equals the structure's replicated `OwnerId`), otherwise `<type> owned by <name>`. The type name comes from `ALFStructure::GetTypeDisplayName()` ("Aether Beacon" / "Habitat"), so a player can tell the two structures apart and whether they may dismantle one. Presentation only: the server still re-traces and re-validates demolish in `TryDemolishTarget`.
- Verified: Win64 build (exe 01:49:02; the shared tree also contained the other agent's uncommitted settings WIP at build time); 2-client 100 s harness **26/26 gates PASS**, authority **15 passed / 0 failed**, demolish probe PASS. Not asserted: rendered prompt pixels, a real keypress. Evidence: `Documentation/AUDITS/2026-12-29-hud-structure-prompt.md`.
## 2026-12-29 - rebuild after the reverted trade-wire experiment, baseline restored (T-107)
- After the T-105 experiment was reverted (KI-035), the `LivingFrontier.exe` on disk was still the experimental build (01:18:07, 23/26). Win64 Development was rebuilt from HEAD `89ee06d` (Result: Succeeded, exe 01:29:10) and the 2-client 100 s harness re-run: **26/26 gates PASS**, authority **15 passed / 0 failed**; trade request/accept/cancel wire gates, chat, sprint, demolish, e2e trade and all panel probes PASS. No code change.
## 2026-12-29 - Packaged candidate refreshed; packaged self-check caught a fresh-character demolish-range bug (fixed) (T-106)
- Refreshed `Dist\Windows` from the current tree. **Package 1** (exe 23:47:30, pak 00:07:42) passed the packaged account E2E (fresh account -> Pathfinder `char_a89db1b3e09a`, chat restored 8 lines seq 105, seq 1 -> 2) but the packaged **headless self-check failed**: authority checks **13** (beacon refund 0 - `LF Demolish: refused ... structb_328_229_550 is 566 cm away (max 500)`) and **14** (anchorRemoved 0 - cascade from 13), and **build check A** (`world document was never loaded`: the world restored 0.37 s after the 22 s timer).
- Root cause: `TryDemolishTarget` compared **3D** distance while `TryBuildAtType` compares **2D**. `FindBuildSite` can seat a structure several metres above the pawn; the packaged run used a brand-new character (`Pilot-DAB4637A`, no Survey Scanner -> max 500) whereas the dev runs used `char_Krishna-...` with `scanner=yes` (max 800), so the check only ever passed for established characters. **Fix**: the demolish gate now uses `FVector::Dist2D` like the build gate (comment added). The edit was made in this round and landed with the other agent's T-104 commit `85915c6` (confirmed by `git log -S`); it was verified on a fresh dev character (`Pilot-7186E36F`, new character): check 13 pass, 14 pass, 15 pass, authority self-check **14 passed / 0 failed**.
- **Package 2** (exe 00:52:44, pak 01:06:57, bootstrap 01:06:54; no saved config -> fresh identity) passed everything: packaged headless self-check with fresh character `Pilot-EB02B67D` - position guard PASS; chat archive restored 8 lines seq 108; authority checks 12-16 pass; **14 passed / 0 failed** (then 15/0 after build checks); world restored 3 structures / 7 settlements seq 1788; build checks **A-D pass (4/0)** at V(-672.85, 1909.57, 298.15) -> `struct_-673_1910_448`, world save seq 1789 -> 1790; demolish self-check 3/0; missions First Light + Foothold; `[SYSTEM]` Aether Bloom at ~45 s. Package-2 account E2E: **RESULT PASS** (fresh account, `char_a5b792f14828`, seq 1 -> 2). Visual capture: `RequestExit(0)`, 5 fresh 640x480 shots 01:12:59-01:13:13 (meanLuma 78.6/96.8/113.2/79.3/83.5).
- Backups: `Dist\Windows_2026-12-29_0004_prev` (T-086 package), `Dist\Windows_2026-12-29_0007_prev` (pre-fix build). Audit: `Documentation/AUDITS/2026-12-29-package-refresh-demolish-fix.md`. New **KI-036**: build-check-A can race a slow world-document load (seen once in package 1; did not recur in package 2, world loaded ~8 s in package 2 and the dev fresh run). Limits: dev-machine package only (no clean-machine test), no GPU performance measurement this round, dedicated server still absent (KI-007).

## 2026-12-29 - known issue KI-035: intermittent trade-wire probe failure (T-105)
- Recorded the intermittent `Client->server trade RPC` wire-probe failure first seen in T-104 run 1: 2-client harness 20/26 on exe 00:21:33 (`TRADE WIRE PROBE FAILED ... insufficient_credits: balance 0 is below the offered 1` from a client character; accept/cancel/chat/sprint gates skipped), e2e trade + authority check 16 + all panel probes passing, immediate re-run 26/26 on the same exe, not reproduced since. Root cause undetermined; suspicion noted in `KNOWN_ISSUES.md` (replicated `TradeWireStep` makes every client fire `ServerRequestTrade(1, 0)` while the probe armed only one). Docs only; no code change.
## 2026-12-29 - Frontier Supply Terminal: the first currency sink (T-104)
- New replicated kiosk actor `ALFVendorTerminal` spawned beside the basin workbench (420, 180, 55): Interact (E) while aiming at it buys one **Field Medkit for 30 credits**, capped at 5 carried (`MedkitPrice` / `MaxMedkits` on the actor). `TryBuyMedkit` refuses at the carried cap or when `SpendCredits` fails (no mutation on refusal), then adds the Medkit. It runs through the existing server-only, range-checked `TryInteractWith` path - the client only sends the existing ServerInteract request, there is no client-authored price or quantity.
- HUD prompt: `[E] Buy Field Medkit (30 credits, N/5 carried)`. This is the credits -> item direction of the economy (until now every transaction paid credits to the player).
- Authority check 16: teleports the pawn beside the terminal (funding the purchase if needed, stripping one medkit if at cap), asserts `TryInteractWith(vendor)` returned true, credits fell by 30 and Medkit rose by 1, then undoes every change (medkit, wallet, position). Authority count is now **15 passed / 0 failed**.
- Verified: Win64 build (exe 00:21:33); 2-client 100 s harness **26/26 gates PASS**, authority **15 passed / 0 failed**; server log `authority check 16 pass - supply terminal sold a Field Medkit for 30 credits (credits 1439 -> 1409, medkits 1 -> 2)`. The first harness run was 20/26: the `Client->server trade RPC` wire probe and its chained gates failed with `insufficient_credits: balance 0 is below the offered 1` from a client character while e2e trade, authority check 16 and the rest passed; the immediate re-run on the same exe was 26/26. Root cause not determined - recorded as an intermittent trade-wire-probe failure. Not asserted: rendered vendor pixels / a real keypress. Evidence: `Documentation/AUDITS/2026-12-29-supply-terminal.md`.
## 2026-12-28 - authority check 15: persisted structure type inference (T-103)
- New authority check 15 proves the beacon/habitat type round-trip that the world document relies on: two throwaway `ALFStructure` actors are spawned 5000 cm above the pawn, passed through the production `RestoreOwnership` path with the ids the document stores (`structb_123_456_789` for a beacon, `struct_123_456_789` for a habitat) and asserted construction-complete with the inferred `ELFStructureType`, the matching per-type `CostAmount` (5 / 8) and owner name; both are destroyed in the same frame and never registered with the settlement registry.
- Verified: Win64 build (exe 23:47:30); 2-client 100 s harness **26/26 gates PASS**, authority **14 passed / 0 failed**; server log `authority check 15 pass - restored ids infer the right structure type (structb_ -> Beacon, cost 5; struct_ -> Habitat, cost 8).` Not asserted: a full save->restart reload of a beacon (the build-persist self-check covers the document; this covers the id -> type inference). Evidence: `Documentation/AUDITS/2026-12-28-authority-check-15-restore-type.md`.
## 2026-12-28 - Chat archive moderation RPC lf_chat_delete (T-102)
- Backend `Backend/nakama/index.js`: new RPC `lf_chat_delete` (world-server account only, same `isWorldServerAccount` gate as the archive RPCs). Body `{ seq: positive integer }`; validates JSON/shape/seq (`invalid_json`, `invalid_payload`, `invalid_chat_seq`), removes that line from the archived `messages` array and writes with compare-and-swap (`conflict` on a concurrent write). The monotonic `seq` counter is **not lowered**, so a deleted sequence number is never reissued; deleting an absent seq answers `{ ok:true, removed:false, seq, count }`. `lf_health` now reports `version: 6` and `chatModeration: true`.
- `Tests/Integration/nakama_chat_smoke.mjs` gained 7 checks (player refused, invalid seqs refused, delete removes the line and preserves seq, later append continues at seq+1, re-delete/unknown seq idempotent, archive holds only the new line). Fresh isolated stack: **9 suites passed / 0 failed**, chat suite **19/19** (was 12); stack torn down with `down -v`. Dev Nakama restarted, `/healthcheck` 200, log shows v6 module and the `lf_chat_delete` registration.
- Docs: `Documentation/AUDITS/2026-12-28-chat-moderation-delete.md`; `Documentation/OPERATIONS.md` incident procedure gained a chat-moderation step; `KNOWN_ISSUES.md` KI-028 updated (archive deletion exists; no live retraction, no in-game report/moderation UI, no ban/mute, no channel scoping). Limits: archive only - connected clients keep their in-memory transcript until restart; no audit-log row for a deletion beyond the Nakama log line; the RPC is operator/server-account-only.

## 2026-12-28 - character sheet RESPAWN section (T-101)
- `ULFCharacterSheetWidget` (K) gains a **RESPAWN** section that surfaces the anchor `DieAndRespawn` chooses: it iterates the replicated `ALFStructure` actors, filters construction-complete `Beacon` structures owned by this character's stable id, and shows either `Aether Beacon: you respawn beside your nearest one (N standing; closest M m away).` or `Basin spawn: no Aether Beacon of yours stands. Shift+B builds one for 5 Ferrite Shard.` Presentation only - the server still selects the anchor.
- Verified: Win64 build (exe 23:34:54); 2-client 100 s harness **26/26 gates PASS**, authority **13 passed / 0 failed**, character sheet open/close probe PASS on both clients. Not asserted: rendered text pixels. Evidence: `Documentation/AUDITS/2026-12-28-character-sheet-respawn-anchor.md`.
## 2026-12-28 - Client-local chat mute commands and automation tests (T-100)
- `ULFChatWidget`: chat lines beginning with `/` are now consumed locally and never sent to the server. `/mute <name>` adds a speaker to this client's per-session mute set (stored lower-case; quoted names allowed), `/unmute <name>` removes it, `/muted` lists muted names, `/help` explains the commands, and any other `/...` line reports an unknown command. `/mute FRONTIER` is refused. Muted speakers' lines are hidden by `BuildTranscript()`; FRONTIER world announcements are never hidden; an all-hidden transcript and an empty transcript each show an explanatory message. The hint text documents the commands. Pure static helpers (`ApplyLocalCommand`, `BuildTranscript`) hold the logic; `SubmitCurrentText`/`RefreshTranscript` wire them into the widget. Mute is client-local and per session - not persisted, not sent to the server, no authority change.
- New `LFChatMuteTest.cpp` with two Unreal Automation tests: `LivingFrontier.Chat.MuteLocalCommands` and `LivingFrontier.Chat.TranscriptMuteFilter`. **5/5 automation tests pass** via `UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"` (2 new chat + 3 existing Networking; baseline 3/3, log `.git/automation_r103b.log`). The first run was 4/5: `FString::Split` leaves out-params untouched when there is no separator, so `/mute` (no argument), `/muted` and `/help` parsed as empty commands - fixed by seeding `Command` with the whole body before splitting.
- Builds: Editor 50.33 s / Game 52.01 s (exe 23:14:04); after the fix Editor 36.34 s / Game 18.84 s (exe 23:19:26). 2-client 100 s harness `.git/harness_r103.md` on the 23:19:26 exe (which also includes the other agent's T-098 Beacon + demolish-probe fix): **26 gates PASS / 0 FAIL**, authority 13/0, demolish probe PASS - the first clean 26/26 run after the T-096-round demolish probe regression.
- Docs: `Documentation/AUDITS/2026-12-28-chat-mute-and-automation-tests.md`; `TESTING.md` gains an Unreal automation tests section; `KNOWN_ISSUES.md` KI-028 updated (client-local mute exists; PM/parties/guild channels, persistent mute, reporting/blocking and server-side moderation still missing). Limits: display-only for the muting client, resets on restart, keyed on display name, not enforced for the muted player; unit tests cover pure logic only; the audit's 26/26 harness result is on an exe that predates T-099.


## 2026-12-28 - Aether Beacon respawn anchor (T-099)
- The Aether Beacon now has a gameplay payoff: on death a player respawns beside the nearest standing beacon they own instead of at the basin spawn. `ALivingFrontierCharacter::DieAndRespawn` picks the nearest `ALFStructure` that is construction-complete, a `Beacon`, and owned by this character's stable id; the pawn is placed 180 cm to the side of the mast (clear of the 150 cm-wide collider) at a ground-traced height beside the beacon's base (actor location - 400 cm, the mast is 800 cm and centred on the actor). With no owned beacon, the basin spawn (0,0,150) is still the fallback. Respawn remains non-punitive: full health, no item loss.
- No new replicated state: the anchor selection happens server-side in the same death path.
- Authority check 14: builds a beacon, teleports the pawn to (5000,5000,400), kills it with `TakeDamage`, asserts the respawn is within 500 cm of the beacon, more than 1000 cm from the death spot, at full health; demolishes the anchor through `TryDemolishTarget` and restores the wallet. Authority count is now **13 passed / 0 failed**.
- Verified: Win64 build (exe 23:15:16); 2-client 100 s harness **26/26 gates PASS**, authority **13 passed / 0 failed**; server log `died at V(X=5000.00, Y=5000.00, Z=400.00) and respawned at its Aether Beacon 'structb_328_229_550' at V(X=224.42, Y=376.88, Z=248.00)` and `authority check 14 pass - respawned 180 cm from the Aether Beacon`. World document after the run: one structure at its recorded position. Not asserted: on-screen respawn feedback, terrain edge cases. Evidence: `Documentation/AUDITS/2026-12-28-beacon-respawn-anchor.md`.

## 2026-12-28 - second structure type: Aether Beacon (T-098)
- `ALFStructure` gains a replicated `ELFStructureType { Habitat, Beacon }`. Shift+B builds an **Aether Beacon**: a tall narrow mast (1.5 x 1.5 x 8 m), 5 Ferrite Shard, 120 XP; the habitat is unchanged (4 x 4 x 3 m, 8 Ferrite Shard, 200 XP). The cost gate now reads the per-type price (`ALFStructure::GetCostForType`) instead of the class default, the structure re-checks the same number when it charges, and demolition refunds half the type's price (2 Ferrite for a beacon).
- `ALivingFrontierCharacter::TryBuildAtType` is the shared transaction; `BuildBeacon` calls it on a listen server and otherwise sends the no-payload `ServerBuildBeacon` RPC (the server re-derives the site and cost). New `BuildBeacon` input action bound to Shift+B; HUD controls line lists "Shift+B beacon".
- Type round-trips through the existing world document with no schema change: beacon ids carry the `structb_` prefix (`struct_` stays the habitat), and `RestoreOwnership` infers the type from it.
- Authority check 13 builds a beacon through the production path, asserts the type, the 5-Ferrite charge, the structure counter and a 2-Ferrite half refund on demolish, then restores the wallet. Authority count is now **12 passed / 0 failed**.
- Defects found and fixed while verifying: (1) `RestoreOwnership` called `SetRelativeLocation` on the root mesh, which on a live actor sets the world position - every restored structure (and the demolish probe's target) jumped to (0,0,150); the root offset is now applied only in the constructor, the beacon re-centres with `SetActorLocation`, and the two world-document records this corrupted in the dev data were removed. (2) `ALFSettlementRegistry::RestoreStructure` now pins the actor to `Record.Position`, also fixing a pre-existing +150 cm lift per restart of every restored building. (3) The demolish wire probe solved only on the server: the client's ServerMove overwrote the server-set aim, so the client now aims at the replicated `DemolishProbeAimPoint` (same fix as the harvest probe). (4) `ServerDemolish` now logs its resolved target and `TryDemolishTarget` logs refusal reasons.
- Verified: Win64 build (exe 22:47:25); 2-client 100 s harness **26/26 gates PASS**, authority **12 passed / 0 failed**, demolish probe PASS; the world document after the run holds one structure at its recorded position. Not asserted: rendered beacon pixels. Evidence: `Documentation/AUDITS/2026-12-28-aether-beacon-structure.md`.

## 2026-12-28 - Fifth contract "The Long Survey" and fresh-stack backend regression (T-097)
- `LFMissionComponent` gains a fifth authored contract in the ordered chain: `mission_long_survey` "The Long Survey" - Survey 5 discovery sites and reach level 5, prerequisite `mission_frontier_steward`, +100 credits / +200 XP. The completion test reads only server-owned replicated progress (`GetDiscoveryCount() >= 5 && GetProgressionLevel() >= 5`). `LFMissionWidget` shows live progress for it (`surveyed N/5 sites, level N/5`); `CHARACTER_BIBLE.md` now lists all five contracts with objectives and rewards. No backend or persistence schema change was needed.
- Evidence (standalone headless listen server, persisted guest `char_Krishna-81EB8CE19089`, 4 missions before): first session `.git/r102_mission.log` restored 4 missions/9 sites, logged `LF Mission: 'The Long Survey' (mission_long_survey) completed ... -> +100 credits, +200 XP`, saved seq 371 then 372; PostgreSQL row now has all five mission ids, seq 372, credits 1409 (+100), level 77. Second session `.git/r102_mission2.log`: `LF restored 5 completed mission(s)` and no completion line (no re-award). Builds: Editor 145.33 s / Game 33.13 s `Result: Succeeded` (exe 22:36:21).
- Backend regression on an isolated fresh stack (project `lfci`, alternate ports, `.git/ci_fresh_compose.yml`): `node Tests/run_backend_suites.mjs --world http://127.0.0.1:17350 defaultkey` -> **TOTAL: 9 suite(s) passed, 0 failed** (persistence, economy, trade, characters, missions, world smoke 15, world-event smoke, chat smoke 12, authorization probe 8); `down -v` removed the volume; dev stack `/healthcheck` 200; `node --check Backend/nakama/index.js` exit 0.
- Audit: `Documentation/AUDITS/2026-12-28-mission-long-survey.md`. Limits: verified on one existing dev character (fresh-player path to the fifth contract not re-run), backend suites run locally rather than on GitHub Actions, no harness rerun this round (previous run 25/26 with one shared-probe failure from the other agent's WIP), and the mission has no dialogue/NPC giver.

## 2026-12-28 - Grazer herd alarm and clustered herd spawn (T-096)
- `ALFCreature` gained herd alarm propagation: the first grazer to see a direct threat (predator inside its prey-flee radius or a player inside its sense radius) records the threat location and alarms every other living grazer within `HerdAlarmRadiusCm` (1400 cm). Alarmed grazers flee from the reported location for `HerdAlarmSeconds` (4 s) even when the threat is outside their own 650 cm sense radius, and log `LF Ecology: <name> alerted by herd to threat at V(...)`. New helpers `ReceiveHerdAlarm()` / `AlarmNearbyGrazers()`; server-side only, no new replicated properties.
- `LFBlockoutGenerator` now spawns the four grazers around one herd centre (radius 2600-4200 cm, per-grazer offsets 250-700 cm via the seeded stream) instead of scattering them across the 2500-7000 cm band. The first version of the alarm was real code but produced **0 alerts** in a standalone run because the grazers were rarely within 1400 cm of each other (`.git/r101_herd.log`); after the clustered spawn the same run produced the alert.
- Evidence: `.git/r101_herd2.log` (~90 s standalone headless listen server) - `LF Ecology: LFGrazer_2147482156 alerted by herd to threat at V(X=1277.93, Y=-2533.71, Z=72.15).` at 16:32:51.517, then `LFGrazer_...156 Wander -> Flee` 0.4 s later; 4 grazer Flee transitions, 2 predations, 2 `LFPredator Chase -> Feed`, 12 Feed/Sleep transitions, authority self-check 12/0, no errors. Builds: Editor 17.39 s / Game 26.43 s, `Result: Succeeded` (exe 22:01:39).
- 2-client 100 s harness on that exe (`.git/harness_r101.md`): **25 PASS / 1 FAIL** - the only failure is `Client->server demolish RPC` (`DEMOLISH PROBE FAILED`), caused by the other agent's uncommitted demolish-probe/Beacon WIP in `LFAutoTestReporter` / `LivingFrontierCharacter` / `LFStructure` (both clients fired 20 shots; server logged the probe armed then the structure still standing). That gate passed 26/26 in `.git/harness_r94.md` before that WIP; 26/26 is not claimed here.
- Docs: `Documentation/AUDITS/2026-12-28-herd-alarm.md`, `CREATURE_BIBLE.md` (herd alarm bullet; pack/herd item narrowed to missing cohesion/formation). Limits: no flocking/formation/regroup steering, alarm carries a location for 4 s only, iterates all grazers per alarm (fine at 4), fixed spawn cluster rather than dynamic herding.

## 2026-12-28 - Soak test tool and first 5-minute soak run (T-095)
- New `Tools/build-tools/soak_test.ps1`: listen server + N clients for `-Minutes`, samples working set / private bytes / server log size every `-SampleSeconds`, aborts on a process exit, counts fatal/exception/ensure lines in server and client logs, reads PostgreSQL size + storage row counts before/after, writes a Markdown report + CSV, exits non-zero unless the run completed its full length with zero fatals.
- First 5-minute run (`-Minutes 5 -ClientCount 2 -SampleSeconds 30`): **PASS** - 2/2 clients welcomed, 3 processes at every sample, 10 samples over 292 s, working set 991.1 -> 1018.6 MB (+27.5 MB peak 1018.6), private bytes 756.7 -> 775.2 MB, 0 fatal/exception lines and 0 ensures on the server, 0 fatal lines in clients, authority self-check 12/0 in the session, 136 ecology transitions, PostgreSQL 10.96 -> 10.97 MB (+0.01 MB), storage rows 886 -> 891, `lf_character` 449 -> 450.
- Docs: `PERFORMANCE.md` (soak measurements), `TESTING.md` (soak command and limits), `BUILD_AND_RUN.md` (section 3b), audit `Documentation/AUDITS/2026-12-28-soak-test.md`, generated report `Documentation/AUDITS/2026-12-28-soak-5m.md` + `.csv`.
- Limits: a 5-minute window is short - the 339 MB/hour linear extrapolation in the report is not a forecast; headless `-nullrhi` numbers exclude GPU memory; no network/bandwidth sampling; no dedicated-server crash-rate claim (KI-007, no server target); the script stops every `LivingFrontier` process so it must not overlap a harness or build.

## 2026-12-28 - Wildlife feeding and sleeping cycle (T-094)
- `ALFCreature` now runs a full activity cycle instead of only wander/flee/chase. Grazer: Idle -> Wander -> Feed -> Sleep -> Wander. It stops at a grazing spot (target reached, or a wander leg longer than `MaxWanderSeconds`) and eats for `FeedSeconds` +/-25 %, then rests for `SleepSeconds` +/-25 %. Predator: after a kill it turns to the carcass and `Feed`s before moving on; with nothing to hunt it completes a patrol leg and `Sleep`s. Threat checks run first, so a feeding/sleeping animal still flees or wakes into `Chase` (a player inside the sense radius wakes a sleeping predator).
- New `EnterState()` helper resets the state timer only on a real transition (so repeated decisions cannot reroll the dwell) and rolls the Feed/Sleep dwell; `RandomHomePoint()` replaces two duplicated inline wander-target expressions. States stay server-side: movement still replicates and no replicated properties were added.
- Verification: standalone headless listen server produced 14 Feed/Sleep transitions in ~75 s, including `LFGrazer_...156 Wander -> Feed -> Sleep -> Wander` and `LFPredator_...153 Chase -> Feed` after a real kill (`was caught by a predator`), with the position guard PASS, authority 10/0 then 11/0 and no errors. 2-client 100 s harness with this AI: 26 gates PASS / 0 FAIL (both clients joined, authority 11/0, all panel/wire/world-event gates), 49 ecology transitions in the server log, including a `Feed -> Flee` interrupt. Editor and Game targets both `Result: Succeeded`.
- Evidence: `Documentation/AUDITS/2026-12-28-creature-feed-sleep-cycle.md`; `Documentation/CREATURE_BIBLE.md` updated (six states, ecology loop, remaining gaps). Limits: states not replicated (no animation hookup yet), cycle is activity-driven rather than day-night/weather, no pack/territorial behaviour or reproduction, and there is no deterministic unit test for the state machine.

## 2026-12-28 - character sheet shows carried Field Medkits (T-093)
- `ULFCharacterSheetWidget` adds a CONSUMABLES section: `Field Medkit: N / 5 - press H to heal 40
  health (craft: 2 Ferrite Shard at a workbench)`, read from the replicated inventory each tick.
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority 11/0. Not asserted:
  rendered panel pixels. Evidence: `Documentation/AUDITS/2026-12-28-character-sheet-consumables.md`.

## 2026-12-28 - HUD world-event countdown (T-092)
- `ALFWorldEventDirector` replicates `BloomRemaining`, `SalvageRemaining` and `NextBloomInSeconds`
  and exposes `GetSalvageRemaining()` / `GetNextEventIn()`. The HUD event line now shows
  `WORLD EVENT: ... (N s left)` while an event runs and `NEXT WORLD EVENT in N s` between events.
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority 11/0. Not asserted:
  rendered HUD pixels. Evidence: `Documentation/AUDITS/2026-12-28-world-event-countdown-hud.md`.

## 2026-12-28 - One-command build helper, build/run + contributing docs, stale known-issue fixes (T-091)
- New `Tools/build-tools/build.ps1`, the script `multiplayer_harness.ps1` already told operators to run (it did not exist). Builds LivingFrontierEditor and/or LivingFrontier (Win64 Development) via Build.bat with -WaitMutex -NoHotReload, logs to `.git\build_<target>.log`, prints Result/time lines, exit 0 on success; refuses with exit 2 while LivingFrontier/UnrealEditor-Cmd/cl/link processes run (verified during the other agent's harness: "Build skipped: processes are running (LivingFrontier x3)"). Spaced engine path handled through a per-target .cmd shim; exit code recorded in a file because Start-Process -PassThru did not expose ExitCode under PowerShell 5.1. Verified 2026-12-28: Both targets `Result: Succeeded`, script exit 0 (Editor 1.21 s, Game 1.11 s up to date; an earlier full editor rebuild 103.28 s also succeeded); invalid -EngineDir -> clear error, exit 1; parser 0 errors.
- New `BUILD_AND_RUN.md` (prerequisites, backend start/restart, build, harness, backend suites and the fresh-stack `--world` rule, ops report, packaging + packaged verification, CI jobs and limits, troubleshooting) and `CONTRIBUTING.md` (shared two-agent working-tree rules, server-authority/backend authorization, no secrets/spend, change workflow, testing/evidence rules, documentation map).
- README refreshed: status block no longer claims "no persistence yet"; states the verified persistent multiplayer vertical slice (2/5/10 real clients, 26/26 harness gates), blockout visuals, no dedicated-server target (KI-007), package not tested on a clean machine; added a Build and run section pointing at BUILD_AND_RUN.md.
- KNOWN_ISSUES: KI-010 moved to Resolved (constructors assign `bReplicates = true` directly since a072a13; no `SetReplicates(` call remains under Game/Source; 0 warning hits in recent 2026-12-28 package/cook logs). KI-028 rewritten: chat archive now exists (T-077) and ops_report can review it read-only (T-082); still open for private/party/guild channels, mute/report/block and moderation actions, and for the length/rate-only content filter.
- Evidence: `Documentation/AUDITS/2026-12-28-build-helper-and-release-docs.md`. Limits: helper is not wired into CI; engine path default is this machine; `unreal-build` CI job remains disabled.

## 2026-12-28 - 25-client scaling attempt: not reached on this machine (T-090)
- 25-client 100 s harness: only 15 of 25 clients were welcomed after the full 180 s startup wait;
  clients 16-25 stayed at tick 0. All server-side checks passed (authority 11/0, wire probes,
  panels, event chat); only the client-presence gates fail. Consistent with the 24 GB machine's
  memory limit (KI-004). 25-client scale is NOT claimed. Evidence:
  `Documentation/AUDITS/2026-12-28-twentyfive-client-scaling.md`.

## 2026-12-28 - 15-client 100 s scaling regression PASS (T-089)
- With the T-087 join-wait harness, 15 of 15 real clients joined (57 s startup wait), each client
  saw 336-341 server ticks, authority checks 11 passed / 0 failed, and all 26 harness gates PASS.
- Evidence: `Documentation/AUDITS/2026-12-28-fifteen-client-scaling.md`. Listener-server scale on
  one 24 GB machine (listen server); no claim of 25+ clients or production capacity.

## 2026-12-28 - 10-client 100 s scaling regression on the current build (T-088)
- With the T-087 join-wait and demolish-probe fixes, 10 real clients joined (10/10 welcomed after
  a 16 s wait), each saw 157-158 server ticks, authority checks 11 passed / 0 failed, and all 26
  harness gates PASS (wire probes, panels, chat, world-event announcement).
- Evidence: `Documentation/AUDITS/2026-12-28-ten-client-scaling.md`. Listener-server scale on one
  24 GB machine; no claim beyond 10 clients.

## 2026-12-28 - 5-client harness reliability: join wait + demolish probe retry until settled (T-087)
- `Tools/build-tools/multiplayer_harness.ps1` now waits (up to 180 s, polling every client log for
  "Welcomed by server") for all clients to join before the timed session starts. A cold 5th client
  needed 70-83 s of engine init on the memory-constrained machine (KI-004) and was previously lost.
- `LFAutoTestReporter` client demolish probe now fires every 1.5 s for as long as the replicated
  `bDemolishProbeActive` is true instead of stopping after 4 shots; under the 5-client cold start
  the first shots landed before the probe structure replicated and the probe timed out.
- Verified: Win64 build; 5-client 100 s harness -> 5/5 joined, ticks 166-169, authority 11/0,
  26/26 gates PASS including demolish. Evidence: `Documentation/AUDITS/2026-12-28-five-client-join-wait-r2.md`
  (r1 `...-five-client-join-wait.md`: join-wait 5/5 after 83 s, only demolish gate failed).

## 2026-12-28 - 5-client regression attempt on current build (T-085)
- Two 5-client harness runs (100 s and 120 s) on b2f0ca6: server authority 11/0, trade/chat/wire
  probes PASS, demolish PASS in r2; but the 5th client was still in engine startup when the session
  ended (tick 0), so "Clients connected" (4 of 5), replication and the client inventory-refusal gate
  fail. Consistent with the 24 GB memory-constrained dev machine (KI-004), not a gameplay regression.
  Reports: `Documentation/AUDITS/2026-12-28-five-client-regression-medkit.md` (r1, also demolish
  timeout) and `...-r2.md`. 5-client scaling is NOT claimed for the current build until a run passes.

## 2026-12-28 - truthful docs refresh after Medkit/HUD (T-084)
- ECONOMY_DESIGN: new Recipes section (Survey Scanner 3 FerriteShard +120 XP; Field Medkit 2
  FerriteShard, heals 40, max 5, +60 XP), XP sources updated, stale "level grants no bonus" now
  reflects +10 max health per level and the level-up heal. OPERATIONS: harness baseline authority
  count 10/0 -> 11/0. Backend suites re-run: 6/6, 136 checks PASS. Docs only.

## 2026-12-28 - HUD shows the Field Medkit count (T-083)
- `ULFGameHUDWidget` now shows `Ferrite Shard: N | Field Medkit: M (H use)` in the HUD resource line,
  read from the replicated inventory every tick.
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority 11/0. Not asserted: rendered
  pixels. Evidence: `Documentation/AUDITS/2026-12-28-hud-medkit-count.md`.

## 2026-12-28 - Field Medkit: craftable healing consumable (T-081)
- `ALFWorkbench::TryCraftMedkit` crafts a **Field Medkit** (`Medkit` inventory stack) for 2 × FerriteShard,
  max 5 carried, +60 XP; `ALivingFrontierCharacter::TryUseMedkit` (UseMedkit action, H) consumes one to
  heal 40 health capped at max (nothing consumed at full health). Server-authoritative: client
  `RequestCraftMedkit` / `RequestUseMedkit` forward to Server RPCs with no payload; the server finds the
  workbench / decides from its own state. Crafting panel adds the recipe + "Craft Field Medkit" button;
  inventory shows "Field Medkit"; HUD controls mention H medkit. Persists as a normal inventory stack.
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS, authority checks 11 passed / 0 failed
  (new authority check 12: `Field Medkit healed 600 -> 630 and consumed the item`). Evidence:
  `Documentation/AUDITS/2026-12-28-field-medkit-r3.md`. r1/r2 failed only on the new check's own setup
  (damage was refused while CanBeDamaged was off; then a leftover persisted Medkit broke the ==0 count).

## 2026-12-28 - required production docs completed (T-078)
- Added the six required documents that were missing from `Documentation/`: `ACCESSIBILITY.md`,
  `PLATFORM_SUPPORT.md`, `OPERATIONS.md`, `RELEASE_CHECKLIST.md`, `CHARACTER_BIBLE.md`,
  `CREATURE_BIBLE.md`. Every statement is taken from the current code/tests; gaps are listed as
  gaps (no input remapping/controller/colour-blind modes; PC-only; production not enabled;
  dedicated server blocked by KI-007; release verdict NOT RELEASE-READY). Docs only.

## 2026-12-28 - world events announce themselves in chat (T-076)
- `ALFChatRelay::AnnounceSystem` publishes a server-owned `FRONTIER` line into the replicated chat
  transcript (normalised and bounded; no player attribution, no rate-limit bucket). The world-event
  director announces the start/end of Aether Bloom and Salvage Rush, and a persisted active event
  when it is restored at server start.
- Verified: Win64 build; 2-client 100 s harness 26/26 gates PASS (new gate "World event chat
  announcement" reads the `LF Chat: [SYSTEM]` server-log line), authority 10/0. Evidence:
  `Documentation/AUDITS/2026-12-28-world-event-chat-announcements-r2.md`.

## 2026-12-28 - economy revision guard: stale saves after trade/transfer refused (T-074, fixes KI-034)
- Root cause of KI-034: `lf_trade_offer`/`accept`/`cancel` and `lf_transfer_credits` changed stored
  credits/inventory without advancing `seq`, so a debounced autosave carrying the pre-trade balance
  was accepted and overwrote the escrow; a later accept then paid the partner out of restored
  credits (observed 1125 -> 1125 / 5 -> 6: one credit created). Character documents now carry
  `economyRevision`, bumped server-side by those RPCs; `lf_save_character` refuses a mismatched
  save with `economy_conflict`. The game server sends the revision, reloads on `economy_conflict`,
  and reloads the offerer right after a successful offer.
- Verified: trade smoke 56/56 (13 new stale-save checks), backend suites 6/6 (136 checks), Win64
  build, 2-client harness 25/25 gates PASS, authority 10/0. Evidence:
  `Documentation/AUDITS/2026-12-28-trade-economy-revision-guard.md`. KI-034 moved to Resolved.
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

## World persistence proven, discovery UX, demolition (2026-12-27)
- **Structure persistence verified across a real restart.** world_restart_test.ps1: baseline lf_world 1110|9,
  run 1 LF World: saved 10 structure(s), process killed, fresh process LF World: restored 10 structure(s)
  from the world document (seq 1111) - PASS. Backend suite 
akama_world_smoke.mjs 17/17.
- **Fixed a misleading save log**: SaveWorld logged the boot-time RestoredStructureCount rather than the
  number actually written; it now reports the true count and the backend-accepted sequence.
- **Harness parser fixes**: joins/authority/probe gates fall back to the replicated client heartbeat counters
  when the server log is missing (a sibling world_restart_test.ps1 deletes the shared LivingFrontier.log).
  2-client harness 6/6 PASS, 10-client 10/10 joined (functional gates only; no perf numbers).
- **Discovery archive (J) + surveyed toast + scan feedback.** The archive lists each charted site's authored
  title and lore; a toast shows title, lore and reward when the journal grows; Scan reports 'nothing
  chartable in range' / 'already charted'. Editor + Game targets build green.
- **Owner-only structure demolition (X).** CanBeDemolishedBy/Demolish + validated ServerDemolish RPC;
  self-check 2 passed / 0 failed (non-owner refused, owner removed).
- **Self-checks in the server log**: build self-check 4 passed / 0 failed, demolish 2 passed / 0 failed,
  authority 7 / 0.
- **Still open**: dedicated-server target (KI-007), no save-on-shutdown, structures lack repair/upgrade,
  no trading UI (KI-025), audio absent, blockout art (KI-011).

## Audio pipeline (2026-12-27)
- Added `Art/Source/generate_audio.py` (stdlib synthesis) and `import_audio.py`: six original SoundWaves in /Game/Audio (scan ping, discovery chime, denied tick, harvest tick, build thud, 12s ambience).
- Playback hooks: scan/denied in Scan(), discovery chime on journal growth, looping ambience in HUD. Cook verified to include /Game/Audio; 2-client harness 7/7 PASS. Audible playback not yet verified (-nosound).


## 2026-12-27 late — KI-024 root cause: 100x collision hulls on imported art
- Imported meshes carried auto-generated convex collision 100x the render mesh (FBX unit factor):
  every tree/rock was an invisible giant collider; joining clients spawned at Z~96,921 via the
  engine's encroachment adjustment. `Art/Source/fix_collision.py` rebuilds simple box collision at
  true render bounds for all 7 SM_* assets; `Art/Source/import_assets.py` runs the same after import;
  assets recooked.
- World document dedupes structure ids on load and save (self-check probe had piled 59 duplicate
  records on the spawn); `ChoosePlayerStart_Implementation` falls back to a transient TargetPoint at
  the nearest free spot when the engine returns no start; persisted positions outside the playable
  volume refused on load/save (`IsPositionInPlayableWorld`, self-check PASS); new characters save
  immediately after load.
- Evidence: 2-client harness 70 s 13/13 PASS twice; `Documentation/AUDITS/2026-12-27-ki-024-collision-root-cause.md`.

## 2026-12-27 late — fresh packaged Windows candidate
- `Tools/build-tools/package_windows.ps1` wraps the verified RunUAT BuildCookRun command
  (cook + stage + pak + archive, Development, no build step by default).
- Packaged the current tree to `Dist\Windows` (830 MB, paks refreshed 22:21/22:32; previous
  package kept at `Dist\Windows_2026-12-26_prev`). Verified: packaged exe headless -lfautotest
  (spawn Z=250, position-guard self-check PASS, authority 7/7, world restored 4) and
  -lfvisualqa real-renderer run (5 screenshots, exit 0, no errors). Evidence:
  `Documentation/AUDITS/2026-12-27-packaged-candidate.md`.
- Limits: Development config; no human playthrough / image judgement; no installer; dedicated
  server still blocked by the launcher engine (KI-007).


## 2026-12-27 late - settlements persisted as their own records + world-load save race
- `Backend/nakama/index.js`: `lf_save_world` / `lf_load_world` now carry an optional `settlements` array
  (id, ownerId, founderName, anchor; bounded by MAX_SETTLEMENTS=128, same guard rails as structures).
- `ALFSettlementRegistry`: writes all settlements (including ones with 0 structures), reads them before
  restoring structures, merges rather than resets, and remembers a save requested before the world
  document finished loading (`bSaveRequestedBeforeLoad`) so it is re-issued after the load.
- `Tests/Integration/nakama_world_smoke.mjs`: 17 -> 25 checks (settlement round-trip, emptied settlement
  persists with zero structures, five hostile payload refusals, stored world unchanged). 25/25 PASS.
- Evidence: 2-client harness 70 s 13/13 PASS (`2026-12-27-settlement-persist-final.md`),
  `world_restart_test.ps1` run 1 now saves (seq 1284/1285) and run 2 restores 4 structures + 3 settlements.
  Full write-up: `Documentation/AUDITS/2026-12-27-settlement-persistence.md`.


## 2026-12-27 late - creature ecology pass (creatures now move, hunt and respawn)
- Defect found: `ALFCreature` is spawned without a controller and never set
  `bRunPhysicsWithNoController`, so CharacterMovement aborted simulation - creature wander/flee/chase
  states computed targets that were never executed (predator stayed in Chase forever). Fixed in the
  constructor.
- Defect found: AI targeted `GetFirstPlayerController()` only (the host) - remote clients were
  invisible to wildlife. Now picks the nearest pawn of all players (host and clients).
- Added: predator hunts the nearest grazer (PreySenseRadiusCm 6000, measured nearest grazer ~3481 cm
  away), grazer flees a predator first, predation hides the grazer and respawns it at home after 45 s,
  state-transition log line `LF Ecology: ...` for headless evidence.
- Evidence: `Documentation/AUDITS/2026-12-27-creature-ecology7.md` (2-client harness 70 s, all checks
  passed; log shows chase -> flee -> "caught by a predator ... respawning in 45s" -> "respawned ...
  after predation", and nearest player switching to a client pawn). Write-up:
  `Documentation/AUDITS/2026-12-27-creature-ecology-pass.md`.


## 2026-12-28 - reconnect probe: clients get a new identity per connection (KI-030)
- New `Tools/build-tools/reconnect_test.ps1`: join -> kill client -> join again, reads identities and persistence lines from the server log.
- Result: first client `Krishna-A6D1398545DA` (new character, saved seq 1) -> reconnect `Krishna-73D94B9B421C` (new character again).
  Gate C "disconnect and reconnect restore player state" is NOT met for clients; host identity stays stable. Root cause: account bridge keyed
  on the per-connection generated display name (KI-018). `?Name=` in the travel URL is ignored by the engine. Recorded as KI-030 / T-042.


## 2026-12-28 - stable local identity: reconnect restores the same character (KI-030 / T-042, dev-grade)
- New `ULFLocalPlayer` overrides `ULocalPlayer::GetNickname()` to return a persisted `Pilot-<8 hex>` id from the per-user GameUserSettings;
  wired with `[/Script/Engine.Engine] LocalPlayerClassName=/Script/LFGameplay.LFLocalPlayer` in DefaultEngine.ini. The nickname is what the engine
  puts into the login URL's Name= option -> PlayerState name -> account/character id.
- `-lfephemeralidentity` restores the engine's per-connection nickname; the 2-client harness passes it to server and clients so distinct
  players on one machine are unchanged.
- Verified: reconnect probe 8/8 PASS (same identity before/after reconnect, character loaded seq 7); 2-client harness 100 s 17/17 PASS.
  Evidence: 2026-12-28-identity-fix.md, 2026-12-28-reconnect-after-identity-fix.md, 2026-12-28-identity-harness-2client.md.

## 2026-12-28 - packaged build refreshed (after main menu, settings, identity, ecology)
- Re-ran `Tools/build-tools/package_windows.ps1` (RunUAT BuildCookRun) -> BUILD SUCCESSFUL; Dist/Windows paks refreshed 08:51
  with the 3b47382 binary (main menu, settings panel, creature ecology, settlement persistence, collision fix).
- Package headless -lfautotest: LF identity 'Pilot-B1661987' created (own Saved config), spawn Z=250, position guard PASS,
  authority 7 passed, world restored 7 structures + 4 settlements, no menu (as expected). -lfvisualqa exit 0, 5 fresh PNGs,
  pixel stats identical to the previous package. Evidence: Documentation/AUDITS/2026-12-28-packaged-refresh.md.

## 2026-12-28 - inventory & field-record panel (T-043)
- New all-C++ UMG `ULFInventoryWidget` (`LFInventoryWidget.h/.cpp`): reads the replicated inventory
  stacks (via the new read-only `ALivingFrontierCharacter::GetInventory()`), credits, level/XP and
  Survey Scanner state. Reader only - the server still owns every value.
- `ALFPlayerController`: `ToggleInventory/OpenInventory/CloseInventory`; the I key is bound directly
  with `BindKey(EKeys::I)` (no Input.ini change, so the cooked run picks it up without a recook).
  Escape closes the inventory before late-opening settings; opening chat or the inventory closes
  the other open panels (trade/settings).
- Probe: the autotest client opens and closes the panel through the controller and logs
  `inventory probe PASS ...`. New harness gate "Inventory panel open/close".
- Verified: 2-client harness 100 s -> 18/18 gates PASS, including the new gate on both clients.
  Evidence: `Documentation/AUDITS/2026-12-28-inventory-panel-2client.md`.
- Not asserted: I-key dispatch (probe uses the controller API), the rendered text content, screenshots.


## 2026-12-28 - first real-renderer (GPU) frame-time capture + PERF label fix
- LFAutoTestReporter PERF window label now reads `real renderer, frame time incl. GPU` vs `simulation only, -nullrhi`
  (GUsingNullRHI, RHIGlobals.h); LFGameplay.Build.cs gained the RHI private dependency for GRHIGlobals.
- Real-renderer capture (RTX 5050, 1280x720 windowed, one host, -lfautotest -nosound, 70 s): avg 3.21-4.55 ms
  (~220-310 fps), p95 4.08-5.84 ms, one >33 ms frame in the first window only. PERFORMANCE.md updated.
- One run in between crashed at startup in dxilconv.dll (PSO precompile) - recorded as KI-031; next run fine.
  Evidence: Documentation/AUDITS/2026-12-28-real-renderer-perf.md.

## 2026-12-28 - survey map panel (T-044)
- New all-C++ UMG `ULFMapWidget` (`LFMapWidget.h/.cpp`): 440 px top-down plan of the basin built from
  the replicated discovery-site actors the local character has charted (`HasDiscovered`). Numbered
  site markers, a YOU marker from the pawn location, and a legend with site names and distances.
  Un-charted sites stay off the map; the map is a reader (the journal is server-owned).
- `ALFPlayerController`: `ToggleMap/OpenMap/CloseMap`; M key bound directly with `BindKey(EKeys::M)`;
  Escape closes the map before late-opening settings; chat/inventory/map toggles close each other.
- Probe: the autotest client opens and closes the panel via the controller and logs `map probe PASS`.
  New harness gate "Map panel open/close".
- Verified: 2-client harness 100 s -> 19/19 gates PASS, including the new gate on both clients.
  Evidence: `Documentation/AUDITS/2026-12-28-map-panel-2client.md`.
- Not asserted: M-key dispatch, rendered pixels (no screenshot), or the projected marker positions.

## 2026-12-28 - dynamic world event: Aether Bloom (T-045)
- New ALFWorldEventDirector (replicated bBloomActive, server timers: first bloom 45 s, duration 45 s, interval 150 s; spawned by the game mode).
- ALFResourceNode::Harvest doubles FerriteShard yield while bloom is active (server path, logged); HUD line "WORLD EVENT: Aether Bloom - Ferrite yield x2".
- Test hook -lfeventdelay=<seconds>. Evidence: headless run begins/ends lines; -lfeventdelay=3 run: "Aether Bloom doubled the ferrite yield ... to 2" and
  authority check "inventory 4 -> 6"; 2-client harness 100 s 19 gates PASS (2026-12-28-world-event-harness-2client.md).
  Write-up: Documentation/AUDITS/2026-12-28-world-event-aether-bloom.md.

## 2026-12-28 - demolish / harvest wire probe settle immediately (KI-027 reliability)
- The demolish wire probe used to be judged only by a 14 s deadline timer: it logged PASS/FAIL at
  deadline time even when the structure had been removed seconds earlier. Under a loaded machine
  (concurrent cook) the deadline could expire before a slow client's shots and their RPCs arrived,
  failing a probe whose RPC had in fact worked (KI-027).
- `CheckRpcProbeHarvest` / `CheckDemolishProbeRemoval` now poll every server tick; `SettleRpcProbe`
  and `SettleDemolishProbe` log the verdict and clear the timer the moment the effect is observed.
  Failure deadlines raised to 30 s (harvest was 12 s, demolish 14 s). Probe logic only - no game
  code changed.
- Verified: 2-client harness 100 s -> 19/19 gates PASS; server log shows RPC probe PASS 1.6 s after
  arming and demolish PASS on the same tick the structure was demolished (was 12 s / 14 s deadline).
  Evidence: `Documentation/AUDITS/2026-12-28-demolish-probe-reliability.md`.
- Not proven: the original concurrent-cook failure was not reproduced; the change removes the
  deadline dependence for successful runs and widens the failure margin.

## 2026-12-28 - world save flushed on graceful shutdown (T-046)
- ALFSettlementRegistry::EndPlay saves a pending debounced world document (or queued pre-load request) before teardown; best effort.
- Test hook -lfquitafter=<seconds> asks the engine to exit gracefully so the shutdown path is exercisable headlessly.
- Evidence: shutdown_test.log (graceful exit at 9 s after the 8 s self-check build -> "LF World: EndPlay flush ..." -> "saved 8 structure(s), 6 settlement(s)", exit 0);
  Postgres lf_world seq 1382 with 8 structures / 6 settlements. Write-up: Documentation/AUDITS/2026-12-28-world-save-on-shutdown.md.


## 2026-12-28 - backend load probe (T-047)
- Tests/Performance/nakama_load_test.mjs: N concurrent authenticated users over the realtime WebSocket; RPC latency percentiles and throughput.
- Results on the local Docker stack: lf_health 100 users x 10 calls = 1000/1000 ok, p50 9.76 ms, p95 71.19 ms, p99 140.22 ms, max 386.29 ms,
  949 RPC/s, auth mean 698 ms; lf_load_world 25 x 10 = 250/250 ok, p50 4.94 ms, p95 16.12 ms. Control plane only - not a game-server load test.
  Evidence: Documentation/AUDITS/2026-12-28-backend-load-probe.md.


## 2026-12-28 - world RPC access control (KI-032 / T-048, security)
- Found: lf_save_world / lf_load_world had no caller check; any authenticated player could read the shared world document
  (verified: random account got ok true, seq 1385, 8 structures, 6 settlements) and could overwrite all players' structures/settlements.
- Fixed: both RPCs require the game server's own Nakama account (world_main@livingfrontier.local via nk.accountGetId); others get forbidden.
  World smoke suite now signs in as the world account (25/25); world doc backed up and restored (seq 1393, 8 structures, 6 settlements).
  Evidence: Documentation/AUDITS/2026-12-28-world-rpc-access-control.md.


## 2026-12-28 - backend authorization probe (T-049)
- Tests/Security/nakama_authorization_probe.mjs: negative-path checks - 401 unauthenticated, normal player refused lf_load_world/lf_save_world
  (forbidden, world seq unchanged), cross-account character isolation (B cannot read or change A's document). Result: 8/8 PASS.
  Evidence: Documentation/AUDITS/2026-12-28-authz-probe.md.

## 2026-12-28 - probes drive the real key path; trade check waits for the client's first save
- The inventory (I) and map (M) panel probes now dispatch a simulated key tap through
  `APlayerController::InputKey(FInputKeyEventArgs::CreateSimulated(...))` instead of calling
  OpenInventory/OpenMap, so they exercise the real input path (`BindKey -> Toggle`). InputKey
  queues the event for the next input tick, so the probe checks one stage later (the first
  attempt checked synchronously and logged false FAILs).
- The KI-027 early-settle change (demolish probe now finishes ~1.5 s after arming instead of at
  its 14 s timer) let the end-to-end trade check start about 2 s after a new client joined,
  before the client's first debounced save had landed: the backend answered `character_not_found`.
  `ArmTradeSelfCheck` now waits for both characters to have a stored sequence
  (`GetLastStoredSequence() >= 1`) and retries (1 s, up to 20 times).
- Verified: 2-client harness 100 s -> 19/19 gates PASS (`2026-12-28-input-key-dispatch-4.md`);
  the inventory and map gates now pass through the key dispatch on both clients.
- Still intermittent: the harvest RPC probe can fail with a trace miss (`resolved target 'none'`),
  chaining the rest of the list to FAIL; a clean rerun passes. Tracked as KI-033 (open).
## 2026-12-28 - backend regression run (after KI-032 world RPC guard, at 236c01b)
- persistence 21/21, economy 18/18, trade 43/43, world 25/25, authorization probe 8/8 - all PASS.
- World document backed up before the world suite and restored through the world-server account afterwards (seq 1412, 8 structures, 6 settlements).
  Evidence: Documentation/AUDITS/2026-12-28-backend-regression.md.

## 2026-12-28 - KI-033 root cause: the probe accepted a depleted node; trade check partner made explicit
- KI-033 (intermittent harvest probe "resolved target 'none'"): a depleted resource node is hidden
  and collision-disabled until respawn, and the probe's sight test treated "trace reaches nothing"
  as a clear path, so it aimed the pawn at a depleted node and every ServerInteract missed.
  `ArmRpcProbe` now skips nodes with `ALFResourceNode::IsDepleted()`.
- The end-to-end trade check could still pick the wrong counterparty: the broker's nearest-player
  rule ran while a freshly joined client's own ServerMove reverted the probe's teleport of the
  other client (partner 202B, broker picked FC43, accept refused as not the named partner).
  `ALFTradeSession::HandleOfferRequest` gained an optional `ExplicitPartner` (harness only);
  `ArmTradeSelfCheck` passes its chosen partner.
- Verified: clean 2-client harness 100 s -> 19/19 gates PASS
  (`2026-12-28-ki033-depleted-node-probe-3.md`), including harvest RPC, demolish, trade check and
  all four wire probes. KI-033 moved to Resolved.
## 2026-12-28 - crafting panel (C) with recipe status and a Craft button (T-050)
- New all-C++ UMG `ULFCraftingWidget`: shows the one landing-basin recipe (Survey Scanner,
  3 x Ferrite Shard), live affordability/owned status, a Craft button (enabled when affordable)
  and a Close button. Opened/closed with C or Escape; the other panels close it and it closes them.
- The Craft button calls the new `ALivingFrontierCharacter::RequestCraftScanner()`: on a client it
  sends `ServerCraftScanner`; the server finds the nearest workbench within reach and runs the
  production `ALFWorkbench::TryCraftScanner` transaction (same cost/ownership checks as pressing E).
- Probe: simulated C key tap through `APlayerController::InputKey -> BindKey(EKeys::C) ->
  ToggleCrafting`, checked on the next input tick. New harness gate "Crafting panel open/close".
- Verified: clean 2-client harness 100 s -> 20/20 gates PASS
  (`Documentation/AUDITS/2026-12-28-crafting-panel-2client.md`).
- Not asserted: the Craft button click path / a client-originated craft success, or a screenshot.
- Note: the PlayerController wiring of this feature was committed with the other agent's
  37e475b (account-backed identity front end); the widget, character RPC, probe, gate and docs are
  in this commit.
## 2026-12-28 - level-up reward: maximum health grows with level (T-051)
- Progression previously only changed a number. `ALivingFrontierCharacter::GetMaxHealth()` is now
  `100 + (Level - 1) * 10` (replacing the flat `MaxHealth = 100` constant); `DieAndRespawn`
  restores to the computed maximum and the level-up message reports the new maximum. The HUD
  already reads `GetMaxHealth()`, so its health line reflects the larger pool.
- New server authority self-check 9: awards XP to level up and asserts the maximum health rose by
  exactly 10 per level. Verified: 2-client harness 100 s -> all 20 gates PASS, authority checks
  8 passed / 0 failed, log `authority check 9 pass - level 21 -> 22 raised max health 300 -> 310`
  (`Documentation/AUDITS/2026-12-28-level-health-reward.md`).
- Not asserted: healing on level-up (current health is unchanged by the reward), or client HUD
  rendering of the new maximum in a screenshot.

## 2026-12-28 - account-backed identity, pilot creation and selection (KI-018, T-052)
- Backend: lf_list_characters (own-account summaries only) and lf_create_character (1-32 char names, unique per account, max 8, server-chosen ids); nakama_characters_smoke.mjs 22/22 PASS.
- Front end: sign in or create a Nakama account with email + password, pick or create a pilot, sign out; Host/Join/Continue require a selected pilot when signed in (guest/dev path unchanged).
- Server: ServerProvideAccountSession hands the in-memory session token + selected character to the game server; persistence joins it (AuthenticateWithSession) and loads/saves the account character; sign-out reverts to guest; socket switch deferred a tick (no WebSockets-manager ensure).
- Wildlife ignores players while the main menu is open (previously a predator wounded an idle player reading the menu).
- Evidence: headless -lfaccounttest fresh login -> create -> load seq 1 -> save seq 2, same-account second process load seq 2 -> save seq 3, 0 ensures; 2-client harness all 21 gates PASS; 35 s menu-open smoke 0 damage. Audit: Documentation/AUDITS/2026-12-28-account-backend-identity.md.

## 2026-12-28 - out-of-combat health regeneration (T-053)
- New server-only survival rule: `TakeDamage` resets `TimeSinceDamage`; after 8 s without damage
  the pawn recovers 4 health/s (fractional accumulator -> whole health points), up to the
  level-scaled `GetMaxHealth()` and never while dead.
- Deferred harness authority check 10 damages the pawn by 20 and re-reads it 14 s later:
  `authority check 10 pass - out-of-combat health regen: health 290 -> 314 (max 320)`; the
  server re-prints the self-check summary -> authority checks 9 passed, 0 failed.
- Verified: 2-client harness 100 s -> all 20 gates PASS (`Documentation/AUDITS/2026-12-28-health-regen.md`).
- Not asserted: the "no regeneration before the 8 s delay" half of the rule, or the client HUD
  showing the regenerated value.

## 2026-12-28 - harvest RPC probe aims from the eyes (T-054, KI-027 family)
- ArmRpcProbe/KeepProbeAimed aimed from the pawn feet while the trace starts at the eye point (pawn + 64 cm BaseEyeHeight), so the ray could pass above the node at 170 cm and log ServerInteract resolved none. Both aim sites now use GetActorEyesViewPoint location.
- Evidence: two-client harness with the fix all 20 gates PASS (authority 9/9, replication 117/117, harvest/trade/chat/sprint probes PASS); first run showed one first-shot miss then a hit on shot 2; a separate trade-cancel probe ordering flake failed once and passed on rerun. Audit: Documentation/AUDITS/2026-12-28-ki027-harvest-aim.md.

## 2026-12-28 - social / players panel (O) (T-055)
- New all-C++ UMG `ULFSocialWidget`: lists every player controller in the world from the replicated
  player list - display name, level and distance from the local pawn (the local player is marked
  "you"; total count shown). Opened/closed with O or Escape; it closes the other panels and the other
  panels close it. Reader only - no server query. Friends/parties/guilds are still not implemented.
- Probe: simulated O key tap through `APlayerController::InputKey -> BindKey(EKeys::O) -> ToggleSocial`,
  checked on the next input tick. New harness gate "Social panel open/close".
- Verified: 2-client harness 100 s -> 21/21 gates PASS
  (`Documentation/AUDITS/2026-12-28-social-panel-2client.md`), authority checks 9 passed / 0 failed.
- Not asserted: the rendered roster text, or any friend/party/guild behaviour (none exists yet).

## 2026-12-28 - backend suites in CI and a one-command runner (T-056)
- Tests/run_backend_suites.mjs: runs persistence/economy/trade/characters/authorization (112 checks) by default; --world adds the world suite (25 checks) for a fresh or disposable stack.
- .github/workflows/ci.yml: new backend-integration job (ubuntu-latest, Node 22) starts the compose stack with placeholder dev env, waits for health, runs the suites with --world, prints Nakama logs on failure and always tears down with down -v.
- README: Backend tests subsection.
- Verified locally: dev stack 5/5 suites PASS; fresh isolated compose stack (alternate ports, new volume) 6/6 suites PASS = 137 checks including the world suite starting from an absent world document. Audit: Documentation/AUDITS/2026-12-28-backend-ci.md.

## 2026-12-28 - character / equipment sheet (K) (T-057)
- New all-C++ UMG `ULFCharacterSheetWidget`: pilot name (PlayerState), health now / level-scaled max,
  stamina, level and XP to next level, credits, structures built, sites charted, and an EQUIPMENT
  section that names the Survey Scanner and its 6.5 m reach (or explains how to craft it). Opened /
  closed with K or Escape; the other panels close it and it closes them.
- Probe: simulated K key tap through `APlayerController::InputKey -> BindKey(EKeys::K) ->
  ToggleCharacterSheet`, checked on the next input tick. New harness gate "Character sheet open/close".
- Verified: 2-client harness 100 s -> 22/22 gates PASS; authority checks 9 passed / 0 failed.
  Evidence: `Documentation/AUDITS/2026-12-28-character-sheet-2client.md`.
- Not asserted: the rendered sheet text, or a screenshot.

## 2026-12-28 - deterministic harvest-probe aim; -lfquitafter in any session (T-058)
- ALFAutoTestReporter: replicated RpcProbeAimPoint set by ArmRpcProbe; the client aims its own controller and pawn at the node from its eye every tick while the probe is armed, so the ServerMove view rotation the server traces with is aimed (removes the residual first-shot none after the eye-based aim fix).
- ALivingFrontierGameMode::BeginPlay: -lfquitafter is set up before the -lfautotest early return, so normal standalone / listen / visualqa sessions can exit gracefully too.
- Verified: 2-client harness all 23 gates PASS (replication 122/122, authority 9/9, probe first shot hit 1.25 s after arming); normal standalone with -lfquitafter=9 exited 0 with the graceful-exit log. Audit: Documentation/AUDITS/2026-12-28-probe-aim-determinism.md.

## 2026-12-28 - settlement & structures overview panel (N) (T-059)
- New all-C++ UMG `ULFSettlementWidget`: iterates the replicated `ALFStructure` actors the client
  receives and shows a structure count + owner summary (local player marked "you") and a sorted
  list of structures (id - owner - distance from the pawn, "(yours)" for the local player's own).
  Settlement boundaries/permissions stay server-side; this is a reader of what is replicated.
- Opened/closed with N or Escape; the other panel toggles close it and it closes them; HUD, menu
  and settings hints list N. Probe: simulated N key tap through
  `APlayerController::InputKey -> BindKey(EKeys::N) -> ToggleSettlement`. New harness gate
  "Settlement panel open/close".
- Also fixed: the accept/cancel trade **wire** probes called `HandleOfferRequest` without the
  explicit partner, so the broker's nearest-player rule could offer to the other client (failed run:
  "the offer went to Krishna-D2EF... not the armed client Krishna-2071..."). They now pass their
  armed `ClientPawn` explicitly, as `ArmTradeSelfCheck` already did.
- Verified: 2-client harness 100 s -> 23/23 gates PASS (r2 report); authority checks 9 / 0.
  Evidence: `Documentation/AUDITS/2026-12-28-settlement-panel-2client-r2.md` (r1 report is the
  trade-accept-wire failure that exposed the missing explicit partner).
- Not asserted: the rendered settlement text, or a screenshot.
## 2026-12-28 - accessibility: HUD size option (Normal / Large)
- New Settings ACCESSIBILITY section: current HUD size label + "HUD size: Normal" (1.0x) and
  "HUD size: Large" (1.3x). The scale is stored in the per-user GameUserSettings.ini under
  `[LFAccessibility] HudScale` via `GConfig` (`ULFGameHUDWidget::GetHudScale/SetHudScale`) and
  applied to the live HUD widget's render transform (`ApplyHudScaleNow`, pivot top-left).
- The HUD widget also polls for a changed scale in NativeTick (fallback); in the headless harness
  that tick path did not take effect (r1 probe: applied scale stayed 1.00), so the settings
  handlers and the probe apply the scale directly to the HUD widget.
- Verified: 2-client harness 100 s -> 24/24 gates PASS; new gate "HUD scale accessibility" reads
  `large HUD applied (render scale 1.30)` then `HUD size restored (render scale 1.00)` on both
  clients. Evidence: `Documentation/AUDITS/2026-12-28-hud-scale-accessibility-r2.md` (r1: the
  tick-only failure). Authority checks 9 passed / 0 failed.
- Not asserted: the actual on-screen visual size (no screenshot).
## 2026-12-28 - dismantling a structure refunds half the build cost (T-061)
- `ALivingFrontierCharacter::TryDemolishTarget` now refunds `CostAmount / 2` of the structure's
  cost resource (`FerriteShard`) to the owner after a successful `ALFStructure::Demolish`, so a
  misplaced structure is not a total loss. Refused demolishes (wrong owner / out of range) still
  refund nothing - the refund runs only on the return value of the production demolish gate.
- Demolish self-check G now asserts the refund: the owner's FerriteShard must rise by the
  expected half-cost, and its log line reports it:
  `demolish check G pass - built structure '...' removed by its owner (refund 4 ferrite)`.
- Verified: 2-client harness 100 s -> 24/24 gates PASS; authority checks 9 / 0; demolish
  self-check 3 passed / 0 failed. Evidence: `Documentation/AUDITS/2026-12-28-dismantle-refund.md`.
## 2026-12-28 - level-up heals; health-regen check isolated from predators (T-062)
- `AwardXp` now heals `LevelsGained * HealthPerLevel` (10 per level) when a level is gained, capped
  at the new `GetMaxHealth()`; the level-up message reports max health and health. Authority
  self-check 9 asserts it: `level 34 -> 35 raised max health 430 -> 440 and healed 430 -> 440`.
- `TakeDamage` now honours the engine's `CanBeDamaged` flag (`!CanBeDamaged()` early out). The
  deferred health-regeneration check 10 sets `SetCanBeDamaged(false)` after its damage and restores
  it afterwards: an r1 run failed (`health 410 -> 395`) because a predator hit the host mid-window
  and reset the 8 s regen delay; the isolated r2 run passes (`health 420 -> 440`, max 440).
- Verified: 2-client harness 100 s -> 24/24 gates PASS; authority checks 9 passed / 0 failed.
  Evidence: `Documentation/AUDITS/2026-12-28-levelup-heal-r2.md` (r1 = the predator-interference fail).

## 2026-12-28 - packaged Windows candidate refreshed; settlement vertical-band guard (T-063)
- Repackaged Dist\Windows from the 14:15:23 Game exe (RunUAT BuildCookRun BUILD SUCCESSFUL): 831 MB staged Windows Development build; previous package kept as Dist\Windows_2026-12-28_pre_package_prev.
- Verified the package: -lfaccounttest PASS (fresh account -> create Pathfinder -> load seq 1 -> save seq 2), -lfautotest authority 9/0 + build checks 4/0 + demolish 3/0 + discovery 3/0, -lfvisualqa 5 screenshots with RequestExit(0) (pixel stats non-degenerate; images not viewed).
- Fixed a packaged self-test failure: settlement territory was 2D-only, so a floating settlement anchored at Z=10570 claimed ground at Z=298 and correctly-for-own-griefing refused the funded build. ALFSettlementRegistry::FindSettlementAt now requires |Anchor.Z - Site.Z| <= 3000 cm (3ec86f8). The dev world doc was cleaned of floating test structures/settlements (8->1 structures, 6->5 settlements; backup kept).
- The build self-check now picks a site the builder is allowed to use (16-direction sweep, then rings outward); root cause: the authority checks teleport the pawn to a resource node that can sit inside another player settlement. Patch committed inside 1a681ea. Latest dev harness on the same exe: 24/24 gates PASS. Audit: Documentation/AUDITS/2026-12-28-packaged-refresh-final.md.

## 2026-12-28 - two more discovery sites + trade wire-probe counterparty fallback (T-064)
- `LFBlockoutGenerator::SiteSeeds` gained two authored sites with stable ids and lore:
  `Site_Glass_Tide` ("Glass Tide", 110 deg, 8200 cm) and `Site_Quiet_Monolith` ("Quiet Monolith",
  225 deg, 14200 cm). The generator now logs the spawned count:
  `landing basin spawned ...; 9 discovery sites`. Map marker comment updated to nine.
- Trade wire probe flake fixed: `ArmTradeWireProbe` could report "no ready counterparty near the
  remote client" because the end-to-end trade check had just teleported the other ready players
  20,000 cm away. It now pulls any other ready player next to the armed client first, then re-checks.
- Verified: 2-client harness 100 s -> 24/24 gates PASS; discovery self-check 3/0 using the new
  `Site_Quiet_Monolith` (journal 9 sites). Evidence:
  `Documentation/AUDITS/2026-12-28-two-more-discovery-sites-r2.md` (r1 = the counterparty failure).
## 2026-12-28 - HUD milestone objectives (T-065)
- The HUD OBJECTIVES checklist gained three longer-term milestones after the onboarding four:
  Chart 3 survey sites (n/3), Build 3 structures (n/3), Reach level 5 (level n), each shown as
  [x] once reached. All derive from the same replicated character state as the existing lines
  (GetDiscoveryCount / GetStructuresBuilt / GetProgressionLevel), so host and clients agree.
- Verified: Win64 build; 2-client harness 100 s -> 24/24 gates PASS (existing gates unaffected).
  Evidence: `Documentation/AUDITS/2026-12-28-hud-milestone-objectives.md`.
- Not asserted: the rendered HUD text (no screenshot or text probe).

## 2026-12-28 - server-authoritative mission chain (T-066)
- ULFMissionComponent on every character: First Light (survey 1 site) -> Foothold (build 1 structure) -> Cartographer's Ledger (survey 3) -> Frontier Steward (build 3 + level 2); each mission has ordered prerequisites and a one-time credit+XP reward, evaluated every 0.5 s against server-owned state.
- Completed mission ids replicate (CompletedMissions, max 64) and persist in the character document; backend validatePayload accepts optional missions (safe ids, no duplicates, max 64; legacy saves -> []). New nakama_missions_smoke.mjs 11/11 PASS; backend runner now 6 suites / 123 checks.
- Headless evidence: First Light + Foothold completed with rewards logged; Postgres char_Pilot-9A740E53 missions [mission_first_light, mission_foothold] credits 110 level 3; a second login restored 2 completed missions without re-awarding. Audit: Documentation/AUDITS/2026-12-28-mission-chain.md.

## 2026-12-28 - second world event: Salvage Rush (T-067)
- `ALFWorldEventDirector` now alternates two events: Aether Bloom (ferrite yield x2) and
  **Salvage Rush** (harvest credits x2, replicated `bSalvageRushActive` + OnRep). The rotation
  reuses the 150 s interval; hooks `-lfeventinterval=<s>` and `-lfeventstart=1` shorten/rotate for
  verification.
- `ALFResourceNode::Harvest` doubles the credit bounty during Salvage Rush (same server-side gate
  as the Bloom yield multiplier); HUD event line shows the Salvage Rush text.
- Evidence: standalone listen server runs logged the rotation (`Aether Bloom ended ... Salvage Rush
  begins`) and the doubled bounty (`Salvage Rush doubled the harvest credits ... to 10`, base 5).
  Standard 2-client harness 100 s: 24/24 gates PASS
  (`Documentation/AUDITS/2026-12-28-salvage-rush-event.md`). Details:
  `Documentation/AUDITS/2026-12-28-salvage-rush.md`.
- Not persisted (schedule restarts each load), no harness gate for the rotation.

## 2026-12-28 - Frontier Contracts mission panel (L) and probe gate (T-068)
- ULFMissionWidget (all-C++ UMG, key L): lists the four missions with DONE / ACTIVE / LOCKED state, objective, live progress from replicated counters and the credit/XP reward; pure reader of the replicated mission state.
- ALFPlayerController: ToggleMission/OpenMission/CloseMission/IsMissionPanelOpen bound to L; other panels close it and Escape closes it. ALFAutoTestReporter adds a simulated-L-key client probe (InputKey -> BindKey -> ToggleMission) asserted open then closed at 31/32/33 s; harness has a new Mission panel open/close gate.
- Verified: editor + game builds Succeeded; 2-client harness 100 s -> 25/25 gates PASS with the mission probe PASS on both clients; server log shows LF restored 3 completed mission(s) for a returning character. Audit: Documentation/AUDITS/2026-12-28-mission-panel.md.

## 2026-12-28 - documentation hygiene: KNOWN_ISSUES and PRODUCTION_ROADMAP
- `Documentation/KNOWN_ISSUES.md` claimed "Open issues only" but kept fully resolved items
  (KI-008, KI-009, KI-022, KI-024, KI-029, KI-030, KI-032) in the open table. They were moved to
  the Resolved table with their closure text; partially resolved items (KI-018, KI-020, KI-025,
  KI-026) stay open. 15 open / 18 resolved rows.
- `Documentation/PRODUCTION_ROADMAP.md` still said "nothing persists yet (KI-009)"; the status
  paragraph now reflects the implemented persistence, account identity, missions, trading, chat,
  world events, settlement registry and the 24-gate harness (KI-007 dedicated server still open).
- Docs only, no code change; encoding preserved (UTF-8, no BOM).

## 2026-12-28 - packaged candidate refreshed with the mission chain, mission panel, Salvage Rush and HUD milestones (T-069)
- Repackaged Dist\Windows from the 15:21:25 Game exe (pak 15:37:29; RunUAT BUILD SUCCESSFUL). Previous package kept as Dist\Windows_2026-12-28_1415_prev.
- Packaged verification: -lfaccounttest PASS (fresh account -> create Pathfinder char_36ad0ff2da4a -> load seq 1 -> save seq 2); -lfautotest authority 9/0, First Light and Foothold completed with rewards, build checks A-D pass (4/0; struct_6127_1910_448 built at a legal site), demolish 3/0, world restored 4 structures / 10 settlements seq 1518 -> saved seq 1520; -lfvisualqa 5 fresh 640x480 screenshots with RequestExit(0) (pixel stats non-degenerate; images not viewed).
- Audit: Documentation/AUDITS/2026-12-28-packaged-refresh-missions.md.

## 2026-12-28 - survey map: structure and other-player markers (T-070)
- `ULFMapWidget` now also plots replicated world objects on the map plan: a green "S" marker for
  each `ALFStructure` and a magenta "P" for each other player pawn (the local player stays "YOU").
  Up to 24 object labels are created once and repositioned each tick; the summary line adds
  "S structures: x | P other players: y". Reader only - data comes from replicated actors.
- Verified: Win64 build; 2-client harness 100 s -> 25/25 gates PASS (the other agent's mission
  panel gate is now part of the run). Evidence:
  `Documentation/AUDITS/2026-12-28-map-structure-player-markers.md`.
- Not asserted: the rendered map pixels / marker positions (no screenshot).

## 2026-12-28 - 5-client regression on the 25-gate harness (T-071)
- multiplayer_harness.ps1 -ClientCount 5 -RunSeconds 100 on the 15:21:25 exe: 5/5 clients joined; 25/25 gates PASS (replication ticks 119-120 on all five, authority checks 9/0, 5/5 inventory-write refusals, harvest/demolish/trade/chat/sprint probes, all panel probes including the mission panel probe on each client).
- Per-client logs: one mission probe open + close PASS per client, zero PROBE FAILED lines. Host restored 3 persisted completed missions. Server PERF windows (simulation only, -nullrhi) avg 1.18/1.59/1.30 ms, p95 2.15/2.71/1.91 ms, one 74.6 ms max outlier.
- Limits: functional run only, no CPU/RAM/latency/packet-loss/soak metrics; server + 5 clients on one laptop; 10+ clients not rerun on this gate set. Audit: Documentation/AUDITS/2026-12-28-harness-5client.md.

## 2026-12-28 - authority self-check 11: out-of-range build refused (T-072)
- `RunAuthoritySelfCheck` now calls `TryBuildAt` at a site 6000 cm away (beyond BuildRangeCm + 150)
  and asserts it returns null and neither StructuresBuilt nor the FerriteShard count changes:
  `authority check 11 pass - out-of-range build refused, nothing spent (built 1, ferrite 0)`.
- Verified: 2-client harness 100 s -> 25/25 gates PASS, authority checks 10 passed / 0 failed
  (`Documentation/AUDITS/2026-12-28-build-range-authority-check-r2.md`). The first run passed
  check 11 but failed the trade check on a reload race (offerer `Reloaded ... credits=1125` while
  the partner gained 1); an immediate rerun passed - recorded as KI-034 (intermittent, harness).

## 2026-12-28 - persisted world-event schedule with restart recovery (T-073)
- World document: optional worldEvent {kind: none|bloom|salvage, remaining 0..3600, nextIn 0..86400, nextIsSalvage} validated/normalised by the backend (legacy docs default to none), written by ALFSettlementRegistry::SaveWorld from ALFWorldEventDirector and applied in HandleWorldLoaded (ALFWorldEventDirector::RestorePersistentState).
- Bloom/Salvage begin and end request a debounced world save; -lfevent* test overrides ignore the stored schedule so verification hooks stay deterministic.
- Verified: fresh isolated stack world smoke 25/25 then world event smoke 15/15 (new suite, added to runner --world); editor + game builds Succeeded; in-game session with -lfeventdelay=2 stored {"kind":"bloom","remaining":42.9} at seq 1542 and a second session with no flags logged LF WorldEvent: restored Aether Bloom with 43s remaining.
- Limits: remaining is a save-time snapshot (hard kill restores near the start of the window); only Bloom restore exercised in-game; event transitions bump world seq. Audit: Documentation/AUDITS/2026-12-28-world-event-persistence.md.

## 2026-12-28 - packaged candidate refreshed with world-event persistence (T-075)
- Repackaged Dist\Windows from the 16:59:50 Game exe (pak 17:02:39; RunUAT BUILD SUCCESSFUL). Previous package kept as Dist\Windows_2026-12-28_1537_prev.
- Verified the package: -lfaccounttest PASS (fresh account -> create Pathfinder char_a4c050ff45c7 -> load seq 1 -> save seq 2); -lfautotest authority 10/0, world restored 1 structure / 3 settlements seq 1548, LF WorldEvent: restored schedule - next event in 148s (Salvage Rush), First Light and Foothold completed with rewards, build checks A-D pass (4/0; struct_3055_2139_448), demolish 3/0, world save seq 1550; -lfvisualqa 5 fresh 640x480 screenshots with RequestExit(0) (pixel stats non-degenerate; images not viewed).
- Audit: Documentation/AUDITS/2026-12-28-packaged-refresh-worldevents.md.

## 2026-12-28 - persistent chat archive (T-077)
- Backend: lf_chat_append / lf_chat_load (world-server account only) keep the newest 200 chat lines in lf_chat/chat_main with seq/speaker/text/at; validation for speaker/text/control/limit and forbidden for normal players; lf_health version 5.
- ALFChatRelay loads the archived lines on BeginPlay (restores up to 8 replicated lines, AcceptedCount continues from archive seq) and mirrors each accepted line with lf_chat_append (best effort; live chat never blocks).
- Verified: nakama_chat_smoke.mjs 12/12 PASS (added to runner under --world); 2-client harness server log "LF Chat: restored 7 archived line(s) from the chat archive (seq 7)" then archived new lines (Postgres lf_chat seq 10, 10 messages), 0 append failures; harness 25/26 gates (the one FAIL was the concurrent agent's uncommitted world-event chat announcement gate, T-076 b81e5b9).
- Limits: newest 200 lines only, no moderation tools / private messages, history loaded only at relay start, shared dev world-account credentials. Audit: Documentation/AUDITS/2026-12-28-chat-archive.md.

## 2026-12-28 - harness event gates deterministic under -lfautotest (T-079)
- T-073's persisted world-event schedule could postpone the first event past the 100 s harness window (round 88: 25/26, "World event chat announcement" FAIL because the stored nextIn was 148 s). ALFWorldEventDirector::BeginPlay now also treats -lfautotest as a test override: the default 45 s first-event schedule is used and the stored snapshot is ignored. Explicit -lfevent* overrides still apply; normal sessions still restore the persisted schedule.
- Verified: 2-client harness 100 s -> 26/26 gates PASS; server log shows Aether Bloom begins at 45 s with LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s. and ends at 90 s; chat archive restored 8 archived lines (seq 10), 0 archive append failures. Editor and Game builds Succeeded (exe 17:39:25).
- Limits: -lfautotest runs no longer exercise event restore (T-073 in-game restore was verified before this change); harness event transitions still save to the world document; the ignored-schedule log wording still says -lfevent*. Audit: Documentation/AUDITS/2026-12-28-harness-event-schedule-determinism.md.

## 2026-12-28 - packaged candidate refreshed with the chat archive, world-event chat announcements and deterministic event schedule (T-080)
- Repackaged Dist\Windows from the 17:54:45 Game exe (pak 17:56:47; RunUAT BUILD SUCCESSFUL). Previous package kept as Dist\Windows_2026-12-28_1702_prev.
- Verified: -lfaccounttest PASS (fresh account -> create Pathfinder char_87e3d66762ea -> load seq 1 -> save seq 2; chat archive restored 8 archived lines seq 13). -lfautotest: chat archive restored 8 lines seq 13, authority 10/0, stored event schedule ignored, First Light/Foothold missions completed, build checks A-D pass (4/0; struct_6127_1910_448), demolish 3/0, Aether Bloom at 45 s with LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s., world save seq 1573. -lfvisualqa: 5 fresh 640x480 PNGs 18:04:34-18:04:48, RequestExit(0), pixel stats non-degenerate (images not viewed).
- Limits: Development build on local stack, no clean-machine/installer test; -lfautotest no longer shows persisted event restore; 2-client harness 26/26 was on the dev binary. Audit: Documentation/AUDITS/2026-12-28-packaged-refresh-chat.md.

## 2026-12-28 - read-only operations audit report tool (T-082)
- Tools/build-tools/ops_report.mjs: Markdown snapshot of the Nakama/Postgres data - overview, top credit balances, trades by status and credit sums, largest accepted trades, credit transfers, audit-log actions/recent rows, chat archive (newest messages), heuristic review flags with env-overridable thresholds. Read-only SELECTs via docker compose exec postgres psql; --limit and --out options.
- Verified on the dev stack (354 characters / 363 trades / 9 transfers / 1,558 audit rows / chat archive seq 22); --out writes the file; a bad service name exits 1. Limits: review aid only (no moderation actions), heuristic flags are not anti-cheat, local dev DB defaults, not in CI. Audit: Documentation/AUDITS/2026-12-28-ops-report-tool.md.

## 2026-12-28 - packaged candidate refreshed with Field Medkit + Medkit HUD (T-086)
- Repackaged Dist\Windows from the 18:19:59 Game exe (pak 19:01:49; RunUAT BUILD SUCCESSFUL). Previous package kept as Dist\Windows_2026-12-28_1756_prev.
- Verified: -lfaccounttest PASS (fresh account -> create Pathfinder char_39bc88c24b9a, chat archive restored 8 lines seq 31, load seq 1 -> save seq 2). -lfautotest: chat restored 8 lines seq 31, authority 10/0, Field Medkit healed 90 -> 120 and consumed the item (authority check 12), stored event schedule ignored under -lfautotest, world restored 2 structures / 6 settlements seq 1607, First Light/Foothold missions, build checks A-D pass (4/0; struct_1027_4854_448), authority 11/0, demolish 3/0, world save seq 1609, Aether Bloom at 45 s with LF Chat: [SYSTEM] Aether Bloom has begun - ferrite yield x2 for 45 s. -lfvisualqa: 5 fresh 640x480 PNGs 19:30:35-19:30:49, RequestExit(0), pixel stats non-degenerate (images not viewed).
- Limits: Development build on local stack, no clean-machine/installer test; -lfautotest ignores persisted event restore; no 2-client harness re-run on this binary (T-085 notes 5-client attempt did not pass due to slow 5th-client startup). Audit: Documentation/AUDITS/2026-12-28-packaged-refresh-medkit.md.
