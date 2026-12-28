# 2026-12-28 - Packaged Windows candidate refreshed and verified; settlement territory vertical guard

## Package

- Source: working tree at HEAD `1a681ea` (the other agent's level-up-heal / regen-isolation commit,
  which also carried the build-self-check site-selection patch made during this round) plus the
  uncommitted `LFSettlementRegistry` vertical-band change (committed as `3ec86f8` after the build).
- `Tools/build-tools/package_windows.ps1` (RunUAT BuildCookRun: cook + stage + pak + archive,
  Development, no `-build`) -> **BUILD SUCCESSFUL**, exit 0 (background job output; `uat_package.log`).
- Binary staged: `Game/Binaries/Win64/LivingFrontier.exe` built 14:15:23 (editor + game targets
  built green after the changes; build logs `.git/build_r81_*.log`).
- Output `Dist\Windows`: exe 14:15:23, `LivingFrontier-Windows.pak` 14:21:16 (10.2 MB) + `.ucas`
  (125.6 MB) + `.utoc`, `global.ucas/utoc`, `Engine/`, manifests. Previous package moved to
  `Dist\Windows_2026-12-28_pre_package_prev` (the older `Windows_2026-12-26_prev` remains).

## A defect found and fixed while verifying the package

### Symptom 1 - build self-check refused by a floating settlement

First packaged `-lfautotest` run (`.git/pkg_headless.log`, package of 13:31):

```
LFAutoTest SERVER: authority check 7 pass - build succeeded ...
LF World: restored 8 structure(s) and 6 settlement(s) from the world document (seq 1463).
...
BUILD CHECK C FAILED - funded build did not produce a structure (built 1 -> 1, actor null).
LF Build: refused ... construction transaction declined at V(X=3054.80, Y=2138.99, Z=298.15) (settlement permission or cost).
```

The site was inside `settlement_29_21` anchored at (2948.95, 2064.88, **Z=10570**) and owned by
`char_Krishna-8B7D87D04082` - not the packaged pilot `Pilot-711EA058`. `FindSettlementAt` compared
only the 2D distance (radius 2500), so a settlement registered from a legacy/probe structure far
above the basin claimed ground at Z~298. The persisted world document had 7 of its 8 structures at
Z = 4048..18820 and one settlement at Z = 10570 (test artifacts from earlier probe runs).

Fix:
- `.git/clean_world_highz.mjs` (backup `.git/world_backup_before_cleanup.json`, 2762 bytes) removed
  structures with |Z| > 3000 and settlements whose anchor |Z| > 3000 through the world-server
  account (`lf_save_world`, seq 1467 -> 1468): **8 -> 1 structures, 6 -> 5 settlements**. Removed
  `struct_9fe9fa47` (18600), `struct_2949_2065_820` (18820), `struct_328_229_800` (18350),
  `struct_354_191_447` (5846.8), `struct_328_229_746` (5996.4), `struct_-4783_4517_448` (5398.2),
  `struct_8972_-12116_448` (4048.2) and `settlement_29_21` (10570). Kept `struct_82_57_300` and the
  five ground-anchored settlements.
- `ALFSettlementRegistry::FindSettlementAt` (commit `3ec86f8`) now also requires
  `|Anchor.Z - Site.Z| <= SettlementVerticalToleranceCm` (new property, default **3000 cm**); the 2D
  footprint still lets ledges above an anchor count. The vertical band is generous for normal
  terrain relief while excluding far-above anchors.

### Symptom 2 - build self-check refused by a legitimate ground settlement

Second packaged run after the cleanup (`.git/pkg_headless2.log`, package of 13:52):

```
build check A pass - world document loaded (1 structure(s) restored at boot).
build check B pass - unaffordable build refused.
Error: BUILD CHECK C FAILED ... (built 1 -> 1, actor null)
Warning: LF Build: refused ... construction transaction declined at V(X=-4782.53, Y=4517.39, Z=298.15) (settlement permission or cost).
```

The refusal was correct: V(-4782.53, 4517.39) is the anchor of `settlement_-48_45` (Z=448, owner
`char_Pilot-7050E826`). The authority self-checks teleport the pawn to the first resource node
(`Node->GetActorLocation() + (0,0,60)`); the build self-check then built `FindBuildSite()` 900 cm
in front of the pawn - which in a persistent world can lie inside someone else's settlement.

Fix (in `RunBuildSelfCheck`, `LFAutoTestReporter.cpp`; this hunk was committed by the concurrent
agent inside `1a681ea` because the shared working file was committed whole): before the funded
build, pick a site the builder may actually use - sweep the pawn's facing through 16 directions,
then step outward in rings (3000 cm, 12 directions, up to 8 rings) until
`ALFSettlementRegistry::CanBuildAt(site, builderOwnerId)` passes; log the chosen site; build at it
with `TryBuildAt(BuildSite)`. Checks A/B/C still exercise the production gates.

Third packaged run (`.git/pkg_headless3.log`, final package):

```
authority self-check complete - 8 passed, 0 failed.
LF World: restored 1 structure(s) and 5 settlement(s) from the world document (seq 1480).
build check A pass - world document loaded (1 structure(s) restored at boot).
build check B pass - unaffordable build refused.
build self-check using site V(X=-577.43, Y=-10927.90, Z=298.15) for owner 'char_Pilot-711EA058'.
build check C pass - structure 'struct_-577_-10928_448' built at V(X=-577.43, Y=-10927.90, Z=448.15) (owner 'char_Pilot-711EA058').
authority self-check complete - 9 passed, 0 failed.
build check D pass - building issued a world save (seq 1481 -> 1482).
build self-check complete - 4 passed, 0 failed (world save seq 1482).
demolish self-check complete - 3 passed, 0 failed.
```

No real `Error:`/ensure lines in that log (the only `Error:`-like lines are the benign optional
profiler DLL loads and `0 failed` check summaries). The packaged `-lfautotest` process does not
self-exit; it was stopped via its command line after `build self-check complete` appeared.

## Packaged verification on the final package (exe 14:15:23, paks 14:21:16)

1. **Account E2E** `Dist\Windows\LivingFrontier.exe "LandingBasin" -lfaccounttest=<email>:<password>
   -nullrhi -unattended -nosound -windowed -log -abslog=...` (`.git/pkg_account_final.log`):
   fresh account `pkgfinal-829d69c85d@livingfrontier.local` (user `8546b367-17fd-4ccd-a1f7-b81530d0e3c0`):
   sign-in PASS, character list PASS, created `Pathfinder` (`char_f8211d968110`), session received
   on the game server, `Persistence: using the signed-in account session`, `Restored ... seq 1`,
   `Persistence ready ... (loaded seq 1)`, `PASS account save landed - stored seq 2`,
   `LF AccountTest: RESULT PASS`. The packaged install's guest character
   `char_Pilot-711EA058` independently loaded `seq 11`. No ensures.
2. **Headless self-check** (above, `.git/pkg_headless3.log`).
3. **Real-renderer visual capture** `-lfvisualqa -windowed -unattended -nosplash`
   (`.git/pkg_visualqa.log`): 5 vantage points, 5 screenshots captured 08:57:18-32 UTC (640x480,
   this run's default window size), `done - 5 shot(s) requested`, `RequestExit(0)`.

   | Shot | meanLuma | sd | dark% | distinct 4-bit colours |
   |---|---|---|---|---|
   | LFQA_01_spawn_ground | 77.9 | 80.0 | 49.5 | 173 |
   | LFQA_02_basin_wide | 96.8 | 77.8 | 37.7 | 139 |
   | LFQA_03_ferrite_close | 113.2 | 71.3 | 27.0 | 98 |
   | LFQA_04_scenery_line | 79.3 | 79.8 | 48.2 | 144 |
   | LFQA_05_from_range | 83.5 | 77.4 | 44.7 | 105 |

   (Pillow statistics via `.git/imgstats2.py`.) Screenshots are in
   `Dist\Windows\LivingFrontier\Saved\Screenshots\Windows`.

## Dev-bridge regression

The other agent's 2-client harness run at 14:24-26 (binary built 14:15:23, which includes the
vertical-band guard and the build-site search) passed **24/24 gates**, 0 failed
(`Documentation/AUDITS/2026-12-28-levelup-heal-r2.md`), including replication, authority checks,
harvest/demolish/trade/chat/sprint probes and all panel probes. World document after that run and
the packaged runs: seq 1487, 1 structure, 6 settlements.

## Limits

- The reviewing model has no image input; the screenshots were checked only by non-degenerate pixel
  statistics and the capture log, not by looking at them.
- The vertical band changes territory semantics: a settlement only claims sites within 3000 cm
  vertically of its anchor. Legit ground settlements are unaffected; a future multi-level region
  with playable floors > 3000 cm apart would need a larger band.
- The dev world cleanup is a data repair of test artifacts (backup kept); harness runs still create
  real ground settlements each run, which is why the self-check now selects a legal site.
- The build-site search lives in the test reporter only (`-lfautotest`); the shipping build verb
  still uses `FindBuildSite()` from the player's facing.
- The packaged candidate is a Development build (not Shipping), single-machine tested here; the
  packaged exe's `-lfautotest` process does not self-exit.
- The self-check site patch is part of commit `1a681ea` (T-062) rather than a commit of its own,
  because the concurrent agent committed the shared working file; the registry guard is `3ec86f8`.
