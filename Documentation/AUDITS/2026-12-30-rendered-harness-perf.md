# 2026-12-30 - Rendered 2-client harness on exe 23:01:23: 27/27 gates + real-renderer frame-time windows (T-227)

## Why

The rendered 2-client harness had been run once before (T-211, dev exe 16:44:24) and passed
27/27, but its real-renderer `PERF window` lines (the reporter logs a rolling 10 s frame-time
window when `-lfautotest` runs; `GUsingNullRHI` selects "simulation only, -nullrhi" vs
"real renderer, frame time incl. GPU") were never recorded. The same data from T-209's
rendered session existed only inside a log. This run re-measures on the current dev exe and
writes the numbers down as evidence for the "performance is measured" gate.

## What was run

`multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -Rendered -ReportPath
.git/harness_r139_rendered.md` on the **dev exe 23:01:23** (T-225 build; tree HEAD `e8efbda`).
`-Rendered` = no `-nullrhi`: listen server + 2 clients, each `-windowed -ResX=640 -ResY=480`
on the dev laptop (i7-240H, 24 GB, RTX 5050 Laptop 8 GB). Logs copied to `.git/perf_r139/`
(`LivingFrontier_r139.log`, `client1_r139.log`, `client2_r139.log`).

## Result: gates 27 PASS / 0 FAIL; 0 fatal/ensure in all three logs

- Report `.git/harness_r139_rendered.md` (23:31:27): 2/2 joined, authority 19/0, RPC probe,
  in-game trade + wires, chat + private-message wire, sprint, all panel probes, world event
  PASS (the same full suite as the headless harness - the rendered run also logged HUD ticks
  and the panel screenshots are the T-217/T-223 series).

## Real-renderer frame-time windows (PERF window, frame time incl. GPU, 10 s rolling windows)

| process | windows | frames | avg ms (min-max) | avg fps range | p95 range | worst max | >33 ms frames | >16 ms frames |
|---|---|---|---|---|---|---|---|---|
| server (host) | 11 | 11,237 | 5.47-13.81 | 182.8 -> 72.4 | 8.57-34.90 | **400.00** (first window) | 220 (1.96 %) | 1,065 (9.48 %) |
| client1 | 11 | 11,519 | 7.08-11.77 | 141.2 -> 85.0 | 9.78-35.43 | 317.9 (first window) | 200 (1.74 %) | 1,024 (8.89 %) |
| client2 | 10 | 9,746 | 8.22-11.91 | 121.7 -> 84.0 | 12.15-33.56 | 400.00 (first window) | 205 (2.10 %) | 983 (10.09 %) |

Observations:
- Steady-state windows are roughly 72-180 fps avg per process (server starts ~183 fps, then
  settles into the 80-110 fps range, later windows 72-88 fps); p95 frames mostly 9-35 ms;
  about **2 % of frames exceed 33 ms** and 9-10 % exceed 16 ms in this 3-process laptop run.
- The large max values (318-400 ms) are in the **first** window (map load / shader warm-up).
- Frame times degrade over the 100 s (server 183 -> 72-88 fps). Not investigated here:
  candidates are three rendered processes sharing one laptop GPU/CPU, thermal effects, and
  the accumulating autotest probes; this is not a controlled benchmark.
- Earlier single-host rendered session (T-205, exe 16:05:57, `.git/render_tick_204b.log`):
  server 192 fps avg (p95 7.1 ms, max 23.66, 0 frames > 33 ms) - a quieter, shorter run.

## Limits

- **Not a benchmark**: one dev laptop, 3 rendered processes at 640x480, 100 s, rolling 10 s
  windows that include the autotest's teleports/probes; no frame-time capture on the packaged
  build or on target hardware, no GPU/CPU counters, no frame-time histogram across settings,
  no IQ/compositing measurement. Only these three processes' own frame time is recorded.
- The reporter's window is "frame time incl. GPU" but is measured inside the game loop (it
  does not separate game-thread vs GPU time and does not include display scan-out).
- This run is a verification of the T-225 exe; the packaged candidate `Dist\Windows` is exe
  21:47:00 (T-226) and was not re-measured in rendered mode.

## Evidence files

- `.git/harness_r139_rendered.md`, `.git/perf_r139/*_r139.log` (PERF lines),
  `.git/harness_r139_rendered_out.txt`.
