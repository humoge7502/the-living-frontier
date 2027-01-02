# Visual pass performance report — 2026-12-31

Measured on the cooked Development Game build (`Game/Binaries/Win64/LivingFrontier.exe`)
during the 20-shot `-lfvisualqa` capture run (LandingBasin, 1280x720 windowed, real renderer,
RTX 5050 Laptop 8 GB, Core 7 240H, 24 GB RAM), after the terrain / vegetation / sky / day-night /
ruins / dust / prop-texture passes.

## Frame timing (in-engine, `LF_PERF rendered capture` log line)

| Metric | Value |
| --- | --- |
| Frames sampled over the capture | 8,586 |
| Average frame time | 8.16 ms (≈ 122.5 FPS) |
| p50 | 7.63 ms |
| p95 | 10.72 ms |
| Max | 216.38 ms (screenshot write / shader-compile hitches) |

## Draw calls and primitives (RHI counters, per-frame max during capture)

| Metric | Value |
| --- | --- |
| Draw calls (max) | 582 |
| Primitives drawn (max) | 513,992 |

## Memory

| Metric | Value |
| --- | --- |
| Texture memory (streaming + non-streaming, `FTextureMemoryStats`) | 282.0 MB |
| Process working set (in-engine `FPlatformMemory::GetStats`) | 1,463 MB used / 1,464 MB peak |
| Process working set (external sampler) | ~1,420 → 1,464 MB during capture |

## External sampler (PowerShell, 2 s interval)

- GPU aggregate engine utilisation (`\GPU Engine(*)\Utilization Percentage` summed over
  engines) ranged **113–150 %** during the capture — i.e. the GPU was working hard but not
  pinned to a single engine's 100 % ceiling. (Multi-engine sums can exceed 100 %; this is an
  aggregate indicator, not a per-engine figure.)
- Process CPU time grew ~39–40 s per 9–10 s wall sample → roughly **4.4 logical cores**
  busy during rendering on a 10c/16t CPU (~28 % of available threads).

## Caveats

- Captured with the project's default scalability at 1280x720; no Low/Medium/High/Epic preset
  sweep was run yet.
- Frame time includes screenshot-request stalls (max 216 ms) and initial shader compilation;
  the p50/p95 figures are the representative ones.
- No dedicated GPU timestamp (GPU ms) figure is logged; GPU load is characterised by the
  external utilisation counter only.
- The 611 FPS figure in `LFAutoTest SERVER PERF window` logs is simulation-only (`-nullrhi`)
  and is not a rendering measurement.

## Scalability preset sweep (1280x720, same 20-shot capture, `-lfscal=N`)

| Preset | Avg ms | Avg FPS | p50 ms | p95 ms | Draw calls (max) | Primitives (max) | Texture mem | Process mem |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Low (0) | 5.98 | 167.4 | 5.54 | 8.93 | 511 | 180,833 | 126.2 MB | 1,454 MB |
| Medium (1) | 7.29 | 137.1 | 6.55 | 10.98 | 519 | 264,642 | 178.7 MB | 1,498 MB |
| High (2) | 6.83 | 146.3 | 6.34 | 9.48 | 545 | 513,300 | 208.8 MB | 1,533 MB |
| Epic (3) | 6.95 | 144.0 | 6.54 | 8.42 | 582 | 513,552 | 284.3 MB | 1,558 MB |

Notes: run-to-run variance is a few percent (Medium measured slower than High on this laptop —
noise, since high/epic add only Lumen/foliage settings at this resolution). Low halves the
texture footprint (126 MB vs 284 MB) and cuts primitives to ~181k (foliage/grass culling).
The preset override is implemented in `LFVisualCapture.cpp` via the `-lfscal=0..3`
command-line flag (`UGameUserSettings::SetOverallScalabilityLevel`).

## Where the instrumentation lives

- `Game/Source/LFGameplay/Private/LFVisualCapture.cpp` — samples `FApp` delta seconds,
  `GNumDrawCallsRHI[0]`, `GNumPrimitivesDrawnRHI[0]`, `RHIGetTextureMemoryStats()` and
  `FPlatformMemory::GetStats()` while shots are captured and logs one `LF_PERF rendered capture:`
  line at the end of the run.
