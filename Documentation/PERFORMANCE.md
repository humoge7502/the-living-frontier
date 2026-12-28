# PERFORMANCE — THE LIVING FRONTIER

Measure first (Unreal Insights, frame-time percentiles — averages hide hitches). 60 FPS ≈ 16.67 ms/frame budget.

## Reference development machine (audited 2026-12-24)
Core i7-240H · 24 GB RAM · RTX 5050 Laptop 8 GB VRAM (~4 GB was available at audit time — close apps).
Editor settings for this machine: reduced scalability, small dev maps, incremental builds, async asset processing.
Epic's recommended UE dev spec (32 GB RAM / 8 GB+ GPU) exceeds this laptop — better workstation/cloud GPU is a planned upgrade, not an assumption.

## Budgets to establish in Phase 1 (then enforce)
GPU/CPU frame-time percentiles per scalability profile · VRAM/resident texture budget ·
draw-call & triangle budgets per zone · server tick (20–30 Hz target) CPU per player ·
replication bandwidth per client · load/streaming times. Record every measurement in CURRENT_STATUS.md.

## Rules
Profile before optimizing. Interest management before raw replication tuning. No polygon-count vanity —
visual quality per millisecond is the metric. Free cloud GPU = best-effort batch/experiments only,
never production game servers.

## Measured baseline - headless simulation frame time (2026-12-27)

Harness: `multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 70`, all processes `-nullrhi` (no rendering),
`-nosound`. Instrumentation: `ALFAutoTestReporter::Tick` samples the engine frame delta once per frame and
logs a step every 10 s (`LFAutoTest SERVER|CLIENT PERF ...`). Evidence: `Documentation/AUDITS/2026-12-27-perf-baseline.md`
and the logs in `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs`.

| Process | Window | Frames | Avg | p50 | p95 | Max |
|---|---|---|---|---|---|---|
| Server (listen, 2 clients) | 70.1 s | 7059 | 9.93 ms (~101 fps) | 5.36 ms | 33.60 ms | 400.00 ms |
| Client 1 (process) | 70.0 s | 91781 | 0.76 ms (~1311 fps) | 0.71 ms | 1.17 ms | 14.57 ms |

What this does and does not say:
- It measures **simulation + networking CPU cost only** - the harness runs with no RHI, so GPU, rendering,
  shaders, streaming and audio mix are excluded. It is NOT a game frame-rate claim.
- The client process is not rendering, so its ~0.76 ms average only shows that client-side simulation and
  replication handling are cheap.
- The server's p95 (33.6 ms) and 400 ms max are hitches well outside its 5.4 ms median - causes not yet
  investigated (suspects: autonomous world save round trip, periodic self-checks). Open item.
- No FPS/VRAM measurements on a real GPU, no 5/10-client perf run, no Unreal Insights trace yet.

### Per-window follow-up (same day)

The baseline above was cumulative, so the first frame after map load (clamped by the engine at
400 ms) dominated max and p95. The summary now resets every 10 s window and also counts frames
over 33.3 ms / 16.7 ms. Full 70 s run, 2 clients, all gates PASS:

| Server window (10 s each) | frames | avg | p50 | p95 | max | >33 ms |
|---|---|---|---|---|---|---|
| 1 | 3426 | 2.93 ms | 2.09 | 4.24 | 400.00 | 10 |
| 2 | 3124 | 3.20 ms | 2.58 | 6.96 | 103.93 | 4 |
| 3 | 3341 | 2.99 ms | 2.61 | 5.51 | 11.59 | 0 |
| 4 | 2405 | 4.16 ms | 3.62 | 7.91 | 16.90 | 0 |
| 5 | 2010 | 4.98 ms | 4.18 | 10.26 | 24.82 | 0 |
| 6 | 1939 | 5.16 ms | 4.28 | 10.64 | 31.17 | 0 |
| 7 | 2268 | 4.41 ms | 3.76 | 8.70 | 23.35 | 0 |

Client process windows stayed at ~0.51 ms avg / 0.5 ms p50 / p95 under 0.7 ms, 0 frames over 16 ms.

Reading: the large hitches are confined to the first two windows - startup (400 ms is the engine's
delta clamp) and the period where the self-checks fire (max 104 ms in window 2). Steady-state
windows have **no** frames over 33.3 ms and a p95 of 5.5-10.6 ms. So the "33.6 ms p95" in the
cumulative baseline was a startup artefact, not a steady-state hitch. Still simulation-only
(-nullrhi, no rendering/audio), 2 clients, and the window-2 self-check spike is unexplained in detail.


## 2026-12-28 — real-renderer frame times (first GPU-in-the-loop capture)

A single listen-host process rendered with D3D12 on the NVIDIA RTX 5050 Laptop GPU
(adapter 0, 7910 MB, driver 610.91), 1280x720 windowed, `-lfautotest -nosound`, 70 s. The PERF
window label now distinguishes `simulation only, -nullrhi` from `real renderer, frame time incl. GPU`
(GUsingNullRHI). Windows, 10 s each:

| Window | frames | avg | p50 | p95 | max | >33 ms |
|---|---|---|---|---|---|---|
| 1 | 2794 | 3.58 ms | 3.30 | 5.48 | 60.20 | 1 |
| 2 | 2836 | 3.53 ms | 3.47 | 4.53 | 8.67 | 0 |
| 3 | 2957 | 3.38 ms | 3.35 | 4.28 | 5.48 | 0 |
| 4 | 3114 | 3.21 ms | 3.17 | 4.08 | 6.43 | 0 |
| 5 | 2285 | 4.38 ms | 4.49 | 5.84 | 8.40 | 0 |
| 6 | 2196 | 4.55 ms | 4.56 | 5.60 | 7.14 | 0 |

~220-310 fps at 720p, one host, no clients, no audio. One preceding run with the same binary
crashed at startup in `dxilconv.dll` on a PSO-precompile thread (KI-031); the next run completed
normally. Limits: single process, 720p windowed, no Insights/GPU-time counter, `-nosound`.
Evidence: `Documentation/AUDITS/2026-12-28-real-renderer-perf.md` (`perf_real_render3.log`).

## 2026-12-28 - first soak run (memory stability, headless, 2 clients)

`Tools/build-tools/soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30` - listen server +
2 synthetic clients (`-nullrhi`), 10 samples over 292 s:

| Metric | Value |
|---|---|
| Processes at every sample | 3 (server + 2 clients) |
| Working set (all processes) | 991.1 -> 1018.6 MB (+27.5 MB) |
| Peak working set | 1018.6 MB |
| Private bytes | 756.7 -> 775.2 MB |
| Server log | ~84 -> 141 KB (1,521 lines) |
| Fatal / exception lines | 0 server, 0 clients |
| Ensures | 0 |
| PostgreSQL database | 10.96 -> 10.97 MB (+0.01 MB); +5 storage rows |

Run result: **PASS**. The +27.5 MB is a short-window measurement; the 339 MB/hour linear
extrapolation in the generated report is not a forecast. This is a headless stability/memory
check, not a GPU or MMO-scale measurement. Evidence: `Documentation/AUDITS/2026-12-28-soak-5m.md`
and `Documentation/AUDITS/2026-12-28-soak-test.md`.
