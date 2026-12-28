# 2026-12-28 — Backend load probe: 100 concurrent Nakama users × 10 RPCs (control plane only)

## What was added

`Tests/Performance/nakama_load_test.mjs` (Node, no dependencies beyond the built-in `fetch` and
`WebSocket`): N authenticated users each open the same realtime socket the Unreal client uses and
issue `--calls` RPCs; it reports connection failures, RPC ok/failed counts, latency
mean/p50/p95/p99/max, auth latency and throughput; exit 0 only when all users connected and every
RPC answered ok. RPCs go over the WebSocket because the HTTP `/v2/rpc` gateway is broken in the
pinned Nakama 3.24.0 image (KI-019). `--rpc` selects the RPC: `lf_health` (default, liveness) or
a storage-reading one such as `lf_load_world`.

## Results (local Docker stack: Nakama 3.24.0 + Postgres 16 on the dev laptop)

| Probe | users | calls | ok / failed | elapsed | throughput | mean | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|---|---|---|
| `lf_health` | 5 | 5 | 25 / 0 | 0.21 s | 118 RPC/s | 1.58 ms | 1.31 | 3.54 | 3.97 | 3.97 |
| `lf_health` | 100 | 10 | 1000 / 0 | 1.05 s | 949 RPC/s | 17.64 ms | 9.76 | 71.19 | 140.22 | 386.29 |
| `lf_load_world` (document read) | 25 | 10 | 250 / 0 | 0.38 s | 652 RPC/s | 6.23 ms | 4.94 | 16.12 | 23.53 | 30.63 |

Auth latency (email create + token): 5 users mean 113 ms; 100 users mean 698 ms / p95 892 ms;
25 users mean 194 ms. Every probe's verdict: **PASS** (all users connected, zero RPC failures).

Reading: the control plane handled 100 simultaneous sockets and 1,000 RPCs in ~1 s on this
laptop with no failures; latency grows under concurrency (p50 1.3 → 9.8 ms, p95 3.5 → 71 ms) and
authentication is the slow part when 100 accounts are created at once (mean 698 ms).

## Limits / not claimed

- **Not a game-server load test.** No Unreal process runs, nobody joins a map — this measures the
  Nakama control plane only. It does not claim 100-player gameplay support.
- The load generator and the server share one laptop and one event loop per user in one Node
  process; the numbers are not a capacity plan.
- Single run per configuration, no soak, no packet-loss/latency injection, no CPU/memory sampling
  of the Nakama container.
- 100 new dev accounts are created in the Nakama database per 100-user run (dev data only).
