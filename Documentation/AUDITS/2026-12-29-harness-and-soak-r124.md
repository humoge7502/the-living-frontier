# 2026-12-29 - 2-client harness and 5-minute soak on the current dev exe (T-168)

## Why

The exe at 23:13:35 (tree at `ad3ca6e` code-in-progress / T-167 HUD line; exe built before its
commit) had not been exercised by a 2-client harness or a soak test since T-160..T-164 landed
(Beacon of Hope mission + check G, map `?` marker, S_UI tick, HUD bearings). This round records
a fresh multiplayer regression run and a stability/memory soak on that exe. No code changed.

## 1. 2-client harness - 26/26 gates PASS

- Command: `Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -ReportPath .git/harness_r124.md`
- Report: `.git/harness_r124.md` - `**Verdict: all checks passed.**`, 26 PASS / 0 FAIL.
- Server authority: **19 passed, 0 failed**.
- Discovery self-check in the server log: **A, B, C, D, E, F, G all pass - `discovery self-check
  complete - 7 passed, 0 failed`** (A out-of-range refused; B in-range recorded Site_Basin_Anomaly
  journal 0->1, credits 5->45; C repeat scan paid nothing; D second character charted the known
  site; E full survey paid site reward + completion bonus; F The Whole Basin completed on a full
  journal paying 150 credits; G Beacon of Hope completed with a standing owned Beacon paying 120
  credits / 250 XP).
- Creature voices: server log `LFPredator_2147482151 voice 2 (serial 1)` at 17:54:02 UTC and
  `LFGrazer_2147482154 voice 1 (serial 1)` / `LFGrazer_2147482152 voice 1 (serial 1)` at 17:54:09
  and 17:54:12, plus a second grazer call at 17:54:20 (serial 2) - the T-158 vocalisations fire in
  a real 2-client run.
- All 26 gates listed PASS including the trade wire probes (T-153 fix holding), chat/sprint wire
  probes, settings + all panel probes, world event announcement.

## 2. 5-minute soak - PASS

- Command: `Tools/build-tools/soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30 -ReportPath .git/soak_r124.md`
- Report `.git/soak_r124.md` (+ `.git/soak_r124.csv`), result **PASS**.
- Duration measured 292 s, 10 samples; listen server + 2 real clients.
- Peak working set (all processes) **1025.4 MB**; first -> last **989.7 -> 1025.4 MB (+35.7 MB)**;
  extrapolated growth **439.4 MB/hour** (one-off allocator/page growth, not proof of a leak).
- Fatal/exception lines: server 0, clients 0. Ensures: server 0. Clients welcomed 2 of 2.
  Aborted early: no.
- Database: 12.04 MB -> 12.07 MB (+0.03 MB); storage rows 1480 -> 1485; characters 737 -> 738.
- Sample table: t=21.5 s 989.7 MB, 51.6 998, 81.7 987.4, 111.8 1000.3, 141.8 993.8, 171.9 1007.5,
  202.1 997.6, 232.3 999.3, 262.4 1000.2, 292.5 1025.4 (private 758.3 -> 784.9 MB, server log
  92.5 -> 148.7 KB).

## Limits / notes

- The soak measures stability/memory only; it runs no gameplay probes and makes no multiplayer
  gate claim. `-nullrhi` headless processes - numbers are not representative of a GPU client's
  memory. Working set is sampled from outside the process; the engine allocator may hold freed
  pages.
- The exe under test was 23:13:35 local; the other agent's commit `ad3ca6e` (T-167 HUD last
  contract line; the code was in the tree when the exe was linked) landed while the runs were in
  progress. The packaged candidate (exe 22:43:59) was verified separately in T-166.
- 2 clients only for both runs; 5/10-client evidence is the other agent's T-161 (26/26 on exe
  21:12:43).
- Extrapolated 439 MB/hour from a 293 s window is not a long-run leak measurement; the earlier
  5-minute soak (T-095) recorded +27.5 MB over 292 s.
