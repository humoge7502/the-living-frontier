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
