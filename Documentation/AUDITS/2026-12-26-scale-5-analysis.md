# 5-client scaling — findings (2026-12-26)

First attempt at the 5 / 10 / 25 client scaling evidence the brief asks for. This is what the
runs actually showed, including two harness defects found while reading them.

## Runs

| Run | Clients | Window | Gates passed |
|---|---|---|---|
| `2026-12-26-scale-5.md` | 5 | 45 s | 4 / 6 |
| `2026-12-26-scale-5-long.md` | 5 | 90 s | 2 / 6 |
| `2026-12-26-baseline2-after-probe-edit.md` | 2 | 60 s | **6 / 6** |

Same binary for the 90 s run and the 2-client baseline (exe rebuilt 19:10, after the probe edit).

## What passed at 5 clients

- All five client processes **did** join: the server log contains five `Join succeeded` lines
  (last: `Krishna-FEE4F9004400` at 14:02:51.833). The harness reported 4 — see defect 1.
- Replication reached the clients. After the processes were stopped, client4's log shows
  `replicated server tick 140` (27 such lines) and its `authority check 3 pass` line. The harness
  had reported `tick 0` and counted only 3/5 inventory-write refusals — defect 1 again.
- Net driver bound on 7777 and the server's own authority checks passed 2/2 in both runs.

## Finding 1 — the harness reads logs before the process has flushed them

`multiplayer_harness.ps1` takes the client text at line ~138 and stops the processes at ~144.
Lines still in the engine's file buffer are missed, so the gate table under-counts:

- 90 s run reported `4 'Join succeeded'` — the stopped-process log has **5**.
- 90 s run reported `client 4=tick 0` — the stopped-process log has **tick 140** and check3 = 1.
- 45 s run reported `Client inventory writes refused: 4 of 5` — client5's check never landed in
  the read window either.

Fix: stop the processes first (or flush / wait a beat), *then* read the logs. Expected effect:
the 45 s run's failure count drops from 2 to 1 (probe only). Not applied here because the file has
uncommitted changes from another agent; recorded as KI-022.

## Finding 2 — at 5 clients the server is starved on this laptop

Server log, 90 s run:

```
LogNet: Warning: Took too long to receive packets. Time: 11.00 IpNetDriver_...
LogNet: UNetDriver::TickDispatch: Very long time between ticks. DeltaTime: 11.06, Realtime: 11.06
LogNet: UNetDriver::TickDispatch: Very long time between ticks. DeltaTime: 9.82, Realtime: 9.82
```

ServerTicks only reached 140 about 185 s after start (it is a once-per-second counter), i.e. a
large fraction of its ticks were lost to stalls. Free physical memory before the runs was
~5–6 GB of 24 GB; client start-up alone took ~90 s for five clients (the 45 s run had a healthier
machine and still failed the probe).

## Finding 3 — the RPC probe fails at 5 clients but passes at 2

Both 5-client runs armed the probe and then failed:

```
RPC probe armed for pawn 'LivingFrontierCharacter_2147482131' aimed at node ... (baseline harvests 1).
RPC PROBE FAILED - no authoritative harvest arrived after a client fired Interact() (harvests stayed 1).
```

The probe has a **12 s deadline** (`SetTimer(..., FailRpcProbeIfNoHarvest, 12.f, false)`), and the
server was stalling 9–11 s at a time. The most likely explanation is that the deadline fired
before the client's `ServerInteract` was processed, not that the RPC path broke.

Not proven: I did not raise the deadline and rerun. That is the next experiment — it would
separate "probe timeout under load" from "RPC genuinely lost at 5 clients".

## Conclusion

- Multiplayer at 2 clients: all six gates pass (unchanged).
- Multiplayer at 5 clients: connections and replication work; the probe fails and the server
  tick degrades to multi-second stalls. **Not a scaling pass.**
- 10 and 25 clients were not attempted: the machine is already stalling at 5.
- Root cause of the probe failure is not yet isolated; timeout-under-load is the leading
  hypothesis and is testable in one edit.

## Post-fix re-run — 5 clients PASS (2026-12-26 22:27, report `2026-12-26-scale-5-after-los-fix.md`)

Commit `407fd92` (by the other agent on this tree) changed the probe's node selection: it now
tests a clear line of sight from several standpoints instead of aiming at the first node blindly.
The timeout was not changed. Re-running the same 5-client, 45 s window afterwards:

```
[PASS] Clients connected               5 'Join succeeded' for 5 client(s)
[PASS] Server net driver bound          port 7777
[PASS] Server->client replication       client 1=26, 2=26, 3=26, 4=26, 5=26
[PASS] Server authority checks          2 passed, 0 failed
[PASS] Client inventory writes refused  5 of 5
[PASS] Client->server RPC (KI-008)      RPC probe PASS - client-originated ServerInteract
                                        produced an authoritative harvest
Verdict: all checks passed.
```

So the earlier 5-client failures were caused by the probe picking an occluded node (the LOS bug),
not by the server stalls alone. The stall worry is not gone: tick 26 after 45 s (vs 58 in the
first 45 s run) shows the machine is still much slower with 5 clients than with 2. Load remains
high; the gates pass, but this is not a performance measurement.

10 and 25 clients still not attempted.
