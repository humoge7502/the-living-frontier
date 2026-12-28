# 2026-12-28 — First real-renderer frame-time capture (GPU in the loop) + an intermittent PSO-precompile crash

## Why

`Documentation/PERFORMANCE.md` carried only simulation numbers from `-nullrhi` runs; the PERF log
line itself was hardcoded "(simulation only, -nullrhi)" even when the renderer was active. Gate E
asks for measured performance on the real renderer.

## What changed

- `LFAutoTestReporter.cpp`: the PERF window line now prints `GUsingNullRHI ? "simulation only,
  -nullrhi" : "real renderer, frame time incl. GPU"` (via `RHIGlobals.h`).
- `LFGameplay.Build.cs`: added private dependency `RHI` — `GRHIGlobals` is exported by the RHI
  module only (LNK2019 `GRHIGlobals` without it).

## The capture

`Game\Binaries\Win64\LivingFrontier.exe /Game/Maps/LandingBasin -lfautotest -windowed -ResX=1280
-ResY=720 -unattended -nosound -nop4 -abslog=...` — one listen-host process, real D3D12 renderer,
no `-nullrhi`, 70 s. Log `Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\perf_real_render3.log`.

Environment from the log: D3D12, adapter 0 = **NVIDIA GeForce RTX 5050 Laptop GPU** (7910 MB
dedicated, driver 610.91; adapter 1 = Intel Graphics also present), CPU Intel Core 7 240H,
Windows 11 26H2. (The header says "GPU: Intel(R) Graphics" but `LogD3D12RHI: Found D3D12 adapter 0`
is the NVIDIA device that was created — see the log lines.)

| Window (10 s) | frames | avg | p50 | p95 | max | >33 ms | >16 ms |
|---|---|---|---|---|---|---|---|
| 1 | 2794 | 3.58 ms | 3.30 | 5.48 | 60.20 | 1 | 2 |
| 2 | 2836 | 3.53 ms | 3.47 | 4.53 | 8.67 | 0 | 0 |
| 3 | 2957 | 3.38 ms | 3.35 | 4.28 | 5.48 | 0 | 0 |
| 4 | 3114 | 3.21 ms | 3.17 | 4.08 | 6.43 | 0 | 0 |
| 5 | 2285 | 4.38 ms | 4.49 | 5.84 | 8.40 | 0 | 0 |
| 6 | 2196 | 4.55 ms | 4.56 | 5.60 | 7.14 | 0 | 0 |

(≈ 220–310 fps at 1280×720, one host process, no clients, `-nosound`, windowed/unattended — likely
no vsync. An earlier pre-rebuild run at the same settings gave avg 4.66–5.81 ms / 172–215 fps.)

## Intermittent startup crash (KI-031)

The first post-rebuild real-render run crashed at tick 1 (`perf_real_render2.log`):

```
LogThreadingWindows: Error: Runnable thread PSOPrecompilePool #4 crashed.
LogWindows: Error: Unhandled Exception: EXCEPTION_ACCESS_VIOLATION reading address 0x0000000000000008
[Callstack] dxilconv.dll!UnknownFunction
[Callstack] D3D12Core.dll!UnknownFunction
[Callstack] LivingFrontier.exe!CreateIntelExtensionsContext()
[Callstack] ... FD3D12PipelineState::Create() ... FD3D12PipelineStateCacheBase::CreateAndAdd()
... FPSOPrecacheAsyncTask::DoTaskWork()
```

The caller functions are D3D12 PSO-precompile internals (the friendly names are symbol noise); the
crash is inside the D3D shader converter `dxilconv.dll` on the PSO-precompile pool thread. The
very next run with the same binary completed normally (numbers above) — intermittent, not
reproducible on one retry. Recorded as **KI-031** (real-renderer startup crash, external GPU/driver
shader-converter layer); not investigated further. The headless harness (`-nullrhi`) is unaffected.

## Limits / not claimed

- One host process, no clients, 1280×720 windowed; not a multi-client or 4K/Ultra measurement.
- Frame times include the GameThread/RenderThread wait in the reporter's frame loop; no
  Unreal Insights trace, no separate GPU-time counter, no VRAM screenshot.
- `-nosound`: audio mixing cost not included.
- The engine's earlier `-lfvisualqa` runs rendered fine; this is the first capture that also logs
  the reporter's PERF windows on the real renderer.
