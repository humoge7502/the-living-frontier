# Settlement registry + anti-griefing rule — VERIFIED (2026-12-27)

Supersedes the earlier "unverified" note (`2026-12-27-settlement-registry-unverified.md`), which
was accurate when written: the module was failing to link on another agent's in-flight
`LivingFrontierCharacter` refactor, so check 8 had never executed. That refactor landed, the
module links, and the check has now run.

## What was added

- `ALFSettlementRegistry` (`Public/LFSettlementRegistry.h`, `Private/LFSettlementRegistry.cpp`) —
  server-side territory record: anchor, founder, structure count.
- `ALFStructure::TryCompleteConstruction` consults the registry **before** charging and registers
  the structure **after** a successful build.
- Authority check 8 in `LFAutoTestReporter`.

## The rule

There was previously no concept of "someone else's settlement", so anyone could place a structure
anywhere they could afford — anti-griefing was impossible by construction. Now the first structure
on unclaimed ground founds a settlement around itself, and inside that 2,500 cm radius only the
founder may build. The refusal happens before `RemoveResource`, so a blocked attempt costs the
player nothing; registration happens only after success, so a failed build cannot claim land.

## Evidence

Build and cook:

```
Build.bat LivingFrontierEditor Win64 Development   Result: Succeeded
Build.bat LivingFrontier Win64 Development         Result: Succeeded
RunUAT BuildCookRun -cook -nocompile -nopackage    BUILD SUCCESSFUL
```

2 real clients, 40 s (`2026-12-27-settlement-2client.md`):

```
[PASS] Clients connected             2 'Join succeeded' for 2 client(s)
[PASS] Server net driver bound       IpNetDriver listening on port 7777
[PASS] Server->client replication    client 1=tick 62, client 2=tick 61
[PASS] Server authority checks       7 passed, 0 failed
[PASS] Client inventory writes refused   2 of 2
[PASS] Client->server RPC (KI-008)   RPC probe PASS
```

Server log, verbatim — the settlement being founded, then the permission decision:

```
LF Settlement: 'settlement_1_1' founded by 'Krishna-81EB8CE19089' at V(X=81.92, Y=57.36, Z=300.00).
... authority check 7 pass - build succeeded, 8 FerriteShard charged, structure 'LFStructure_2147482136' spawned.
... authority check 8 pass - settlement 'settlement_1_1' owned by 'Krishna-81EB8CE19089';
    founder may build, an intruder is refused.
... authority self-check complete - 7 passed, 0 failed.
```

Check 8 tests the permission decision directly rather than through affordability, so the
"intruder refused" result cannot be explained away by the intruder simply being poor. The
checks rose from 6 to 7 with 0 failures, which is what confirms check 8 is the one that ran.

## Limits — still true, not fixed by this

- **One role: founder.** No members, guilds, invited players, transferable ownership, or
  per-building permissions.
- **Membership by proximity only** — no invite/join flow.
- **Not persisted.** The registry is in-memory; a restart forgets every settlement and structure
  (KI-020).
- **Ownership keys on player *display name***, not a stable account/character id. Two players
  sharing a display name would be treated as the same owner. Fine for a dev slice, **not
  acceptable for release** — this needs a real character id before persistence or sharding.
- **No demolition exists**, so "unauthorised destruction" is vacuously prevented rather than
  enforced.
