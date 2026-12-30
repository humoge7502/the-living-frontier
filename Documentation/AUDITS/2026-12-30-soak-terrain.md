# 2026-12-30 - 5-minute soak on the terrain world (T-207, exe 16:05:57)

## Why

The last soak (T-168, `.git/soak_r124.md`) was on the pre-terrain exe (exe 03:12:50 era,
flat-slab blockout plus the audio additions). Since then the map gained the 80k-triangle
`SM_BasinTerrain` heightfield, the sky-atmosphere/fog pass, grounded props and more; and the
code gained T-187..T-206 (respawn feedback, private messaging, guilds/market backend, HUD
diagnostics). A fresh soak checks that the terrain world is still stable for 5 minutes with
two clients and no memory growth.

## Command

`powershell -File Tools\build-tools\soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30
-ReportPath C:\Users\shubh\game\.git\soak_r131.md` (dev exe **16:05:57**, the build that
includes the T-205 HUD tick diagnostic; released package is still exe 13:59:24).

## Result (`.git/soak_r131.md`): **PASS**

- Duration measured **293 s**, 10 samples, no early abort.
- 2 of 2 clients welcomed; server + 2 clients alive at every sample.
- **0** fatal/exception lines and **0** ensures on the server; **0** fatal/exception lines on
  the clients.
- Working set (all processes), first -> last: **1079.4 -> 1059.1 MB (-20.3 MB)**; extrapolated
  growth -249.3 MB/hour (i.e. no growth over the window).
- DB 13.35 MB -> 13.37 MB (+0.02 MB); storage rows 2183 -> 2187; characters 1166 -> 1167.

### Caveat: one polluted sample

At t = 52.8 s the sample saw **5 processes** (another agent's two extra `LivingFrontier`
processes were running during the soak), so the report's peak working set **2053.9 MB** is not
this session's footprint. The 3-process samples (server + 2 clients) were 1016.4 - 1079.4 MB;
the first/last samples used for the -20.3 MB delta both had 3 processes. The soak script
samples process count from outside and does not attribute processes.

## Limits

- Headless `-nullrhi` processes: memory numbers are not representative of a rendered client's
  GPU footprint; the soak runs no gameplay probes and makes no multiplayer-gate claim (the
  2-client harness 27/27 on this exe is `.git/harness_r132.md`).
- 5 minutes / 2 clients only, dev machine with local Nakama; no long-duration (hours) test.
- Same call as T-168: a stability/memory smoke, not a performance report.
