# 2026-12-31 - Rendered packaged harness on exe 02:22:39 (29/29 twice) and a large frame-time shift that is NOT a code regression (T-241)

## What was run

1. Rendered packaged 2-client harness on the **current T-239 package** (exe 02:22:39, pak
   02:35:50): `multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -Rendered -ExePath
   Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe` twice (logs
   `.git/pkg239_rendered_logs/`, `.git/pkg239_rendered_logs2/`; reports
   `.git/harness_pkg239_rendered.md` 03:08:06 and `..._rendered2.md` 03:17:30).
2. Control: the same rendered harness on the **older package** `Dist\Windows_2026-12-30_2337_prev`
   (exe **21:47:00**, pre-T-225/T-235/T-237/T-238), logs `.git/oldpkg_rendered_logs/`, report
   `.git/harness_oldpkg_rendered.md`.

## Gates

- exe 02:22:39 run 1: **29 PASS / 0 FAIL**; run 2: **29 PASS / 0 FAIL**; HUD `first tick` in
  server + both clients in both runs; **0** fatal/ensure. All 29 gates incl. Guild panel
  create/leave round trip and Market panel read round trip PASS under the real renderer.
- old exe 21:47:00: **27 PASS / 2 FAIL** - the 2 FAILs are the new guild/market probe gates
  this old exe does not contain (27 gates then); expected.

## Frame times (PERF window, frame time incl. GPU, 10 s; averaged per window)

| run | process | windows | avg ms range | p95 range | frames >33 ms |
|---|---|---|---|---|---|
| exe 02:22:39 run 1 (03:08) | server | 19 | **22.71-63.31** (15.8-44.0 fps) | 31.7-110.7 | 2573 |
| | client1 | 9 | 43.19-59.44 (16.8-23.2 fps) | 78.6-121.7 | 1343 |
| | client2 | 9 | 43.92-62.28 (16.1-22.8 fps) | 84.1-124.1 | 1329 |
| exe 02:22:39 run 2 (03:17) | server | 20 | **19.73-56.23** | 30.3-105.8 | 2415 |
| | client1 | 11 | 44.34-74.30 | 78.5-138.9 | 1542 |
| | client2 | 8 | 39.45-64.92 | 66.1-126.4 | 1180 |
| **control: old exe 21:47:00 (03:24)** | server | 24 | **16.85-65.54** | 26.0-124.2 | 2554 |
| | client1 | 13 | 40.68-63.88 | 72.7-123.7 | 1879 |
| | client2 | 10 | 54.82-69.64 | 87.8-143.7 | 1469 |

For comparison: the same rendered harness on exe 23:01:23 at ~00:00 gave server avg
4.14-8.57 ms (241 -> 117 fps), p95 6.2-13.4, 0-1 frames > 33 ms (T-229); the dev-exe run at
23:31 (T-227) gave 5.5-13.8 ms server.

## Conclusion

- The T-239 package's rendered gates pass (29/29 twice, HUD ticks in all three processes).
- The frame times are now ~5-10x worse than the ~00:00 measurements **and the same on the
  older exe 21:47:00** in the control run a few minutes later (server 16.9-65.5 ms, clients
  40-70 ms). So this is **not a regression from T-232..T-238 code**; it is a change in the
  machine/GPU state (thermal throttling after hours of renders/builds, background load, or
  driver state - not investigated). No code or data was changed between the runs.
- Treat current rendered frame-time numbers as an upper bound in a degraded machine state;
  the ~00:00 numbers (T-229) remain the best-case figures. Do not conclude a perf regression
  or an improvement from either.

## Notes

- After run 1 one client (PID 196596) was still alive ~2 min after the report and was killed
  manually; after run 2 the three processes were observed still exiting right after the script
  returned and were gone before the next command. The harness kills clients asynchronously
  (Stop-Process -Force + wait loop); the run-2 evidence was unaffected (29/29, 0 fatal/ensure).
- This supersedes the note in T-229 that the T-229 run was on a different exe: the rendered
  harness now passes on the T-239 package exe too.
## Addendum (03:38) - GPU/CPU state probe

- `nvidia-smi` while idle: 40 C, 9.8 W, SM clock 0. During a rendered `-lfvisualqa` capture (PID 114516) sampled every 3 s: SM clock **2600-2720 MHz** (max 3090), power 26-32 W, 45-51 C, util 44-55 % - **the GPU is not clock-throttled**; adapter selected in both fast (T-229) and slow (T-241) logs is D3D12 adapter 0 = NVIDIA RTX 5050 (same).
- Machine is **on battery** (Win32_Battery BatteryStatus 1 = discharging, charge 23 % -> 20 % during the probe, power plan Balanced). `Win32_Processor` CurrentClockSpeed reports 2500 = MaxClockSpeed 2500 (nominal - not informative). The battery-mode CPU frequency policy is the remaining plausible explanation but is **not confirmed**; no code change, cause of the frame-time shift still undetermined.
- No leftover processes after the probe.

## Addendum 2 (11:35) - AC power: recovered

The same exe 02:22:39 on AC power (11:33): 29/29 PASS, server avg 5.24-10.73 ms (93-191 fps), clients 6.8-9.7 ms, ~0.2 % frames >33 ms - the degradation was the power state (battery vs AC). See `2026-12-31-rendered-harness-ac-power.md`.
