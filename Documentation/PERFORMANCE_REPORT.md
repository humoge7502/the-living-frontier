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
| Server frame time, headless | 2 clients, 100 s `-nullrhi` | avg ~1.2-1.6 ms, p95 ~2-2.7 ms per PERF window; startup/self-check windows show multi-ms hitches | harness logs (`LFAutoTest SERVER PERF`) |
| Soak stability | 5 min, 2 clients, headless | 0 fatals/ensures; working set 991 -> 1019 MB (+27.5 MB), private 757 -> 775 MB, DB +0.01 MB | `AUDITS/2026-12-28-soak-test.md` |
| Backend RPC latency | 100 users x 10 realtime `lf_health` | 1000/1000 ok, p50 9.76 ms, p95 71.19 ms, p99 140.22 ms, 949 RPC/s, auth mean 698 ms | `AUDITS/2026-12-28-backend-load-probe.md` |
| Backend world RPC | 25 users x 10 `lf_load_world` | 250/250 ok, p50 4.94 ms, p95 16.12 ms | same |
| Client scale (functional) | 2/5/10/15 listener-server client processes | gates pass; 25 not reached (memory) | `TEST_RESULTS.md` |

## Known limits

- No GPU/Insights capture at high scalability, no VRAM/texture-streaming measurement, no draw-call
  or triangle budgets per zone yet.
- Real-renderer numbers are one 70 s session in the original blockout world; the art/lighting pass
  changes the visual load and needs a fresh measurement.
- No network emulation (latency/packet loss) numbers; tick rate is the engine default for the
  listen server; no bandwidth-per-client measurement.
- 100-player support is **not** claimed; the backend load probe is HTTP/socket RPC load only.
- Soak is 5 minutes headless; a longer real-renderer soak is outstanding.

## Budgets to enforce next

Re-measure the real-renderer frame time after the art pass (record avg/p95/p99 and max hitch);
add a per-client bandwidth estimate; extend the soak to 30+ minutes with the real renderer on one
client; repeat the 15-client gate after the private-message and art changes; document VRAM use at
Low/Medium/High/Ultra presets on the RTX 5050 8 GB.
