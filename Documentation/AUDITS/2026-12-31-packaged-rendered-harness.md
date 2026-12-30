# 2026-12-30 - Packaged rendered 2-client harness on exe 23:01:23: 27/27 gates, HUD ticks and packaged real-renderer frame times (T-229)

## Why

T-227 recorded real-renderer PERF windows from the dev exe; the **packaged** build had only
been run headless (harness `-nullrhi`) and in the visual-QA capture. This run puts the
packaged exe through the full 2-client gate suite with the real renderer (GPU), checking UMG
ticks and frame times on the package itself.

## What was run

`multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -Rendered -ExePath
Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe -CookedLogsPath
.git\pkg228_rendered_logs -MapPath /Game/Maps/LandingBasin -ReportPath
.git/harness_pkg228_rendered.md` - packaged exe **23:01:23** (T-228 package; SHA-256
`C07A6CBA...`), listen server + 2 clients, each windowed 640x480 on the dev laptop
(i7-240H, 24 GB, RTX 5050 Laptop 8 GB). No other game/build processes were running.

## Result: 27 PASS / 0 FAIL (report 23:58:37, `.git/harness_pkg228_rendered.md`)

- 2/2 joined (`Join succeeded: Krishna-C2A0796A4C72`, `Krishna-B35C19C446EB`), authority 19/0,
  RPC probe, in-game trade + wires, chat + private-message wire, sprint, all panel probes,
  world event chat PASS.
- **HUD ticks in all three processes**: `LF HUD: first tick with character ...` once in the
  server log and once in each client log (UMG runs under the real renderer).
- **0** `Fatal error` / `Ensure condition` in server and both client logs.

## Packaged real-renderer frame times (PERF window, frame time incl. GPU, 10 s windows)

| process | windows | frames | avg ms (range) | fps range | p95 range | worst max | frames >33 ms | frames >16 ms |
|---|---|---|---|---|---|---|---|---|
| server (host) | 11 | 16,808 | 4.14-8.57 | 241.5 -> 116.7 | 6.16-13.42 | 28.98 | **0** | 20 |
| client1 | 11 | 16,224 | 5.23-8.96 | 191.2 -> 111.6 | 7.51-13.84 | 25.87 | **0** | 23 |
| client2 | 10 | 14,110 | 5.94-9.26 | 168.4 -> 108.0 | 7.71-14.16 | 44.67 | **1** | 35 |

- In this run no process dropped below ~108 fps avg; p95 stayed under 14.2 ms; of ~47,000
  frames only 1 exceeded 33 ms.
- This is markedly better than the dev-exe rendered run of T-227 (server 183 -> 72 fps, p95 up
  to 34.9, 220 frames > 33 ms). The two runs were not controlled: T-227 ran around 23:31
  while the other agent was still active, this one at ~23:59 on an otherwise idle machine.
  The difference is attributed to machine load, not to the packaged binary; no conclusion
  about the package being faster is drawn.

## Limits

- Not a benchmark: one dev laptop, 3 rendered processes at 640x480, 100 s, the autotest's
  probes/teleports included in the window; frame time measured inside the game loop; no
  GPU/CPU counters, no settings sweep, no target-hardware run.
- The packaged visual QA (T-228) already captured 19 screenshots; this run adds gates + perf
  only.
- Rendered packaged harness passed without an auth failure; the retry path is dev-exe
  verified (T-221).
