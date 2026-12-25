# Phase 2 authority + replication evidence (2026-12-25)

Companion to `2026-12-25-listen-server-evidence.md`, which recorded the first listen server and
the duplicate-spawn defect. This file records the state **after** the authority work, and it is the
evidence T-013 is judged on.

## What was proven, and how

Three independent claims, each with a line of output that could have failed:

1. **A server exists and clients join it.** `IpNetDriver listening on port 7777`, two
   `Join succeeded` lines.
2. **State flows server → client over the wire.** The replicated `ALFAutoTestReporter` counters
   advance on both clients, and no client increments them locally (`local net mode 3` = `NM_Client`).
3. **The server, not the client, owns gameplay state.** Server-side range rejection, server-side
   acceptance in range, client-side write refusal.

## Build and cook

    Build.bat LivingFrontier Win64 Development -Project=Game/LivingFrontier.uproject -MaxParallelActions=2
    Result: Succeeded

    RunUAT BuildCookRun -cook -nocompile -nopackage -map=/Game/Maps/LandingBasin
    ********** COOK COMMAND COMPLETED **********
    BUILD SUCCESSFUL

Cook warnings (non-blocking, unchanged from Phase 1):
`LogActor: Warning: SetReplicates called on non-initialized actor Default__LFResourceNode` and
`Default__LFWorkbench`. Both set the flag in the constructor CDO; the warning is cosmetic but is
tracked in KNOWN_ISSUES as KI-010 rather than silently ignored.

## Command lines

Server:

    LivingFrontier.exe "LandingBasin?Listen" -nullrhi -NoSound -Unattended -port=7777 -lfautotest \
        -stdout -FullStdOutLogOutput

Client (twice, second one delayed):

    LivingFrontier.exe "127.0.0.1" -nullrhi -NoSound -Unattended -lfautotest \
        -stdout -FullStdOutLogOutput

## Evidence — server authority self-check

Runs 8 s after server start, on a live pawn and a live `ALFResourceNode`, through the same
`ALivingFrontierCharacter::TryInteractWith` the game uses. Not a test-only code path.

    LogLFGameplay: LFAutoTest SERVER: authority check 1 pass - out-of-range harvest rejected.
    LogLFGameplay: LFAutoTest SERVER: authoritative harvest recorded (1)
    LogLFGameplay: LFAutoTest SERVER: authority check 2 pass - in-range harvest accepted, inventory 0 -> 1.
    LogLFGameplay: LFAutoTest SERVER: authority self-check complete - 2 passed, 0 failed.

Check 1 teleports the pawn 1000 m from the node and asserts the harvest is refused and the
inventory does not move. Check 2 puts it in range and asserts the harvest succeeds. A build where
the range gate was removed fails check 1; a build where harvesting was broken fails check 2.

## Evidence — client-side refusal

Both clients attempt a direct `AddResource(FerriteShard, 99)` on their own pawn:

    LFAutoTest CLIENT: authority check 3 pass - client-side inventory write ignored (0 -> 0).   (client 1)
    LFAutoTest CLIENT: authority check 3 pass - client-side inventory write ignored (0 -> 0).   (client 2)

## Evidence — replication reaches both clients

    LFAutoTest CLIENT: replicated server tick 50, harvests 1, authority checks 2 pass / 0 fail (local net mode 3)   (client 1)
    LFAutoTest CLIENT: replicated server tick 51, harvests 1, authority checks 2 pass / 0 fail (local net mode 3)   (client 2)

`harvests 1` is the server's check-2 harvest arriving on both clients. `net mode 3` is `NM_Client`,
so neither client could have produced that number itself.

## Evidence — reconnect

Client 2 was killed mid-session and a new process joined:

    LogNet: UNetConnection::Close: ... RemoteAddr: 127.0.0.1:65251 ... UniqueId: NULL:Krishna-4D6AF85A4AC1...
    LogNet: Join succeeded: Krishna-5ED400414AA3          (3rd distinct join this server run)
    LFAutoTest CLIENT: replicated server tick 121, harvests 1, authority checks 2 pass / 0 fail

The reconnected client received current world state (tick 121, harvest history 1) rather than
starting from zero, so a disconnect does not reset the session's world.

## What this does **not** prove

- **No dedicated-server build.** `-server` on a `Game` target does nothing; `IsRunningDedicatedServer()`
  is false and no net driver is created. The listen server is the current substitute, and the
  Launcher installed build has no Win64 Server platform (see CURRENT_STATUS.md).
- **No human input path.** Headless clients send no movement or interact input, so
  `ServerInteract` was exercised by the reporter's server-side call, not by a real RPC from a
  client. The RPC itself compiles and is validated, but its network round-trip is unproven.
- **No latency, packet-loss, or load testing.** No bots, no soak, no bandwidth numbers.
- **Not a persistence claim.** Nothing here writes to Nakama or PostgreSQL; inventory lives in
  memory for the life of the server process.
