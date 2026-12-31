# PERFORMANCE REPORT — THE LIVING FRONTIER

**This file is an index + summary.** Detailed budgets, methods and measurement logs:
[`PERFORMANCE.md`](PERFORMANCE.md). Raw evidence: `AUDITS/` perf reports. Open perf issues:
`KNOWN_ISSUES.md` (KI-004 dev machine, KI-031 real-renderer startup crash).

## Reference machine (audited)

Core 7 240H (10c/16t) · 24 GB RAM · RTX 5050 Laptop 8 GB VRAM · Windows 11 · UE 5.7.4.
Below Epic's recommended 32 GB spec (KI-004): reduced scalability in the editor, `-NoUBA` builds
when UBA retries under memory pressure, one heavy process at a time.

## Measured results (what is actually known)

| Measurement | Context | Result | Source |
|---|---|---|---|
| Game frame time, real renderer | 1280x720, one host, 70 s | avg **3.2-4.6 ms** (220-310 fps), p95 4.1-5.8 ms, one >33 ms frame (window 1) | `PERFORMANCE.md`, audit 2026-12-28 |
| Game + 2 clients, real renderer, packaged exe 23:01:23 | 640x480 each, 3 processes, 100 s | server avg **4.14-8.57 ms** (241.5 -> 116.7 fps), p95 6.16-13.42; client1 5.23-8.96 ms, p95 7.51-13.84; client2 5.94-9.26 ms, p95 7.71-14.16; **1 frame >33 ms** of ~47,000 | audit 2026-12-31 (T-229) |
| Game + 2 clients, real renderer, dev exe 23:01:23 (other agent active on the machine) | 640x480 each, 3 processes, 100 s | server 5.47-13.81 ms (182.8 -> 72.4 fps), p95 8.57-34.90, 220 frames >33 ms; client1 7.08-11.77 ms; client2 8.22-11.91 ms | audit 2026-12-30 (T-227) |
| Server frame time, headless | 2 clients, 100 s `-nullrhi` | avg ~1.2-1.6 ms, p95 ~2-2.7 ms per PERF window; startup/self-check windows show multi-ms hitches | harness logs (`LFAutoTest SERVER PERF`) |
| Soak stability | 5 min, 2 clients, headless, exe 23:01:23 | **0 fatals/ensures**; working set **1072.6 -> 1065.3 MB (-7.3 MB)**, peak 1096.1 MB, DB +0.01 MB | audit 2026-12-31 (T-230) |
| Soak stability (earlier) | 5 min, 2 clients, headless | 0 fatals/ensures; working set 991 -> 1019 MB (+27.5 MB), private 757 -> 775 MB, DB +0.01 MB | `AUDITS/2026-12-28-soak-test.md` |
| Backend RPC latency | 100 users x 10 realtime `lf_health` | 1000/1000 ok, p50 9.76 ms, p95 71.19 ms, p99 140.22 ms, 949 RPC/s, auth mean 698 ms | `AUDITS/2026-12-28-backend-load-probe.md` |
| Backend world RPC | 25 users x 10 `lf_load_world` | 250/250 ok, p50 4.94 ms, p95 16.12 ms | same |
| Client scale (functional) | 2/5/10/15 listener-server client processes | gates pass; 25 not reached (memory) | `TEST_RESULTS.md` |

## Known limits

- No GPU/Insights capture at high scalability, no VRAM/texture-streaming measurement, no draw-call
  or triangle budgets per zone yet.
- **Machine-state variance (T-241, 2026-12-31 ~03:10-03:25):** the same rendered harness on the T-239 package exe 02:22:39 gave server avg 19.7-63.3 ms (16-44 fps) and clients 39-74 ms, and a control run on the older exe 21:47:00 gave the same slow times (server 16.9-65.5 ms) - so this is the machine/GPU state, not a code regression. **Confirmed (T-245, 11:33): the power state** - on battery at 03:1x vs on AC at 11:33: the same exe on AC gave server 5.24-10.73 ms (93-191 fps), clients 6.8-9.7 ms, 29/29 PASS, ~0.2% frames >33 ms; the ~00:00 numbers (T-229) are the AC best-case figures. Measure perf on AC only.
- Real-renderer numbers now include the post-art build (T-227 dev exe, T-229 packaged exe, both
  exe 23:01:23): single 100 s runs at 640x480 with **three rendered processes on one dev laptop**,
  not a benchmark; the two runs differ a lot (T-229: 0-1 frames >33 ms; T-227: ~2 %, p95 up to
  35 ms, run while the other agent was active) so machine load dominates. No p99, no
  GPU/CPU counters, no per-settings sweep, no target-hardware run.
- No network emulation (latency/packet loss) numbers; tick rate is the engine default for the
  listen server; no bandwidth-per-client measurement.
- 100-player support is **not** claimed; the backend load probe is HTTP/socket RPC load only.
- Soak is 5 minutes headless; a longer real-renderer soak is outstanding.

## Budgets to enforce next

Re-measure the real-renderer frame time after the art pass (record avg/p95/p99 and max hitch) -
**done 2026-12-31** on exe 23:01:23: T-229 (packaged) and T-227 (dev); avg/p95/max and >16/>33 ms
counts recorded, p99 still missing;
add a per-client bandwidth estimate; extend the soak to 30+ minutes with the real renderer on one
client; repeat the 15-client gate after the private-message and art changes; document VRAM use at
Low/Medium/High/Ultra presets on the RTX 5050 8 GB.
