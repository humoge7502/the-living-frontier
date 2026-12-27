# Multiplayer scaling evidence — 2 / 5 / 10 clients (2026-12-26 → 27)

Real client processes against the listen server (`LivingFrontier.exe "LandingBasin?Listen" -port=7777`
plus N independent `LivingFrontier.exe 127.0.0.1:7777` clients), scored by
`Tools/build-tools/multiplayer_harness.ps1` on six gates: join, net driver, server→client
replication, server authority checks, client write refusals, and the client→server
`ServerInteract` RPC producing an authoritative harvest.

| Clients | Gates | Replication (max tick) | Evidence |
|---|---|---|---|
| 2 | **6/6 PASS** | tick 67 | `2026-12-26-baseline2-after-probe-edit.md` |
| 5 | **6/6 PASS** | tick 26 | `2026-12-26-scale-5-after-los-fix.md` |
| 10 | **6/6 PASS** | tick 94 | `2026-12-27-scale-10.md` |

10-client run detail:

```
[PASS] Clients connected             10 'Join succeeded' event(s) for 10 client(s)
[PASS] Server net driver bound       IpNetDriver listening on port 7777
[PASS] Server->client replication    client 1..10 = tick 94
[PASS] Server authority checks       4 passed, 0 failed
[PASS] Client inventory writes refused   10 of 10 client(s) reported a refused write
[PASS] Client->server RPC (KI-008)   RPC probe PASS - client-originated ServerInteract
                                     produced an authoritative harvest
```

## What this does and does not show

Shows: ten independent clients connect to one authoritative server, each receives replicated
state, none can write inventory locally, and a client-originated interaction RPC is accepted and
applied by the server.

Does **not** show: any performance figure. The tick counters here are harness progression
counters, not frame times or tick budgets; no latency, packet loss or CPU/GPU numbers were
collected. It is a functional gate run at N clients, not a load test.

## History of the earlier failures

The first 5-client runs (45 s and 90 s) failed the RPC probe. Two separate defects were involved:

- The probe aimed at the first resource node without checking occlusion, so it could target a
  node hidden behind blockout scenery — fixed in `407fd92` by testing clear line of sight from
  several standpoints.
- The harness read client logs *before* stopping the processes, discarding buffered lines
  (`4 'Join succeeded'` and `client 4=tick 0` were reported while the stopped logs held 5 joins
  and `tick 140`). Tracked as KI-022.

Neither was an RPC or replication defect; both were faults in the test.

## Not attempted

25 clients. Each client is a full game process; ten already consumed most of the machine's free
memory (~7 GB free before the run, ~5–6 GB during earlier 5-client runs). 25 was not attempted
rather than attempted-and-reported-loosely.
