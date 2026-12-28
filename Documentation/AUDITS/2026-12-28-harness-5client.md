# 2026-12-28 - Multi-client regression: 5 clients, 100 s, all 25 harness gates pass (T-071)

## What ran

```
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\multiplayer_harness.ps1 `
    -ClientCount 5 -RunSeconds 100 -ReportPath .git\harness_r85_5c.md
```

on the current binary (`Game\Binaries\Win64\LivingFrontier.exe` built 15:21:25; tree at
`d2dee51` / code `06c5057`). Server (listen, `-lfautotest`, `-lfephemeralidentity`) plus 5 client
processes on this one machine.

## Result: 25 / 25 gates PASS

| Gate | Evidence |
|---|---|
| Clients connected | **5** `Join succeeded` events for 5 clients |
| Server net driver bound | IpNetDriver listening on 7777 |
| Server->client replication | client 1 tick 119, client 2 119, client 3 119, client 4 120, client 5 119 |
| Server authority checks | **9 passed, 0 failed** |
| Client inventory writes refused | **5 of 5** clients reported a refused write |
| Client->server RPC (KI-008) harvest | RPC probe PASS (authoritative harvest) |
| Client->server demolish RPC | demolish probe PASS |
| In-game trade (offer/accept/reload) | trade check PASS |
| trade wire probes (request / accept / cancel) | all PASS |
| chat RPC + chat validation refusals | PASS |
| sprint RPC | PASS |
| settings open/close, quality preset | PASS |
| main menu, inventory, map, social, character sheet, settlement, HUD scale, mission, crafting panel probes | all PASS |

Per-client log check (`Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1..5.log`): each of
the five clients has exactly one `mission probe PASS - mission panel opened` and one
`mission probe PASS - mission panel closed`, and **0** `PROBE FAILED` lines across all five logs.
So the mission-panel probe (simulated L key through `InputKey -> BindKey -> ToggleMission`) ran on
all 5 clients, not just the two the gate wording mentions.

Server log (`...\LivingFrontier.log`):
- `LF restored 3 completed mission(s) for LivingFrontierCharacter_2147482358` (the host's guest
  character carried persisted missions into this session).
- PERF windows (`simulation only, -nullrhi`, 10 s each) during the run:

  | Window | avg ms | avg fps | p50 | p95 | max |
  |---|---|---|---|---|---|
  | 10:18:16 | 1.18 | 844.5 | 1.02 | 2.15 | 74.60 |
  | 10:18:26 | 1.59 | 630.0 | 1.45 | 2.71 | 9.54 |
  | 10:18:36 | 1.30 | 768.6 | 1.23 | 1.91 | 4.71 |

  One ~75 ms outlier in the first window; everything else single-digit ms. These are host
  simulation/network frame times at `-nullrhi` with 5 clients on one laptop - **not** GPU/render
  performance and not a load test.

## Limits

- This is a functional gate run, not a performance/load measurement: no CPU, RAM, network
  latency, packet loss, tick-rate under real play, or long-soak numbers were collected.
- Server and all 5 clients share one machine (16 GB); this says nothing about 10+ clients with the
  current 25-gate harness or about dedicated-server deployment (KI-007 still open).
- The harness's PASS wording for panel probes says "on both clients" even when 5 clients ran; the
  per-client logs above are the authoritative count.
- The other agent's uncommitted `LFMapWidget` changes were not part of the 15:21 binary.
