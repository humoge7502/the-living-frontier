# Demolition: owner-only removal of structures

Date: 2026-12-27

## What this proves

A completed structure can be removed by its owner, and only by its owner. Demolition is a
server-authoritative verb: the client sends no target and no owner id, the server re-traces the
aiming pawn and derives the caller's identity from the same character id the build transaction
recorded.

Shipped path:

- `ALivingFrontierCharacter::DemolishStructure()` — bound to the `Demolish` action, key **X**.
- `ServerDemolish` (Server, Reliable, WithValidation) — carries no payload.
- `ALivingFrontierCharacter::TryDemolishTarget(AActor*)` — re-traces, re-validates range, derives
  owner id via `ULFPersistenceComponent::MakeCharacterId`, then calls `ALFStructure::Demolish`.
- `ALFStructure::CanBeDemolishedBy` — owner-only; refuses empty ids and structures that never
  completed construction.
- `ALFStructure::Demolish` — server-only; asks `ALFSettlementRegistry::UnregisterStructure` to
  decrement the settlement's `StructureCount` (previously incremented on build and on every
  restore, decremented nowhere), then destroys the actor. Destroying the actor is what the save
  loop reads, so the next world write drops the record.
- `ALFSettlementRegistry::UnregisterStructure` — floors at zero and schedules the debounced save.

Permission policy chosen: **owner-only**. Founder or administrative removal is deliberately not
implemented; it is a policy decision with its own audit and moderation requirements.

## Evidence

Build:

```
Build.bat LivingFrontierEditor Win64 Development  Result: Succeeded (exit 0)
Build.bat LivingFrontier Win64 Development       Result: Succeeded (exit 0)
RunUAT BuildCookRun -cook -nocompile ...          BUILD SUCCESSFUL (exit 0)
```

`-lfautotest` server run, captured in `Documentation/AUDITS/demolish_selfcheck.log`:

```
LFAutoTest SERVER: build check A pass - world document loaded (21 structure(s) restored at boot).
LFAutoTest SERVER: build check B pass - unaffordable build refused.
LFAutoTest SERVER: build check C pass - structure 'struct_328_229_800' built at V(X=327.66, Y=229.43, Z=800.00) (owner 'char_Krishna-81EB8CE19089').
LFAutoTest SERVER: build check D pass - building issued a world save (seq 1124 -> 1125).
LFAutoTest SERVER: build self-check complete - 4 passed, 0 failed (world save seq 1125).
LFAutoTest SERVER: demolish check E pass - non-owner refused, structure still standing.
LFAutoTest SERVER: demolish check F pass - owner removed the structure.
LFAutoTest SERVER: demolish self-check complete - 2 passed, 0 failed.
```

Check E drives the production permission gate with a foreign owner id and confirms both the
refusal and that the structure actor survives. Check F demolishes with the owner id and confirms
the actor is actually destroyed. The probe structure is spawned, registered and removed in the
same tick so the check does not alter the persistent world it runs against.

## Regression on the world-restart harness

Run after the demolition change (the harness restores accumulated test structures):

```
== RUN 1: build a structure, let it save ==
   save: LF World: saved 18 structure(s).
== RUN 2: fresh server must restore it ==
   LF World: restored 18 structure(s) from the world document (seq 1119).
  [PASS] Structures survived a server restart: 18 restored.
```

An earlier run of the same harness failed at run 2 with no restore line and an early-boot-only
log; a repeat passed unchanged. No crash dump was produced and the failure was not reproduced, so
it is recorded here as a transient observation rather than attributed to this change.

## Demolition survives a server restart (check G + two-process harness)

The checks above used a throwaway probe structure, so they could not show a removed building
staying gone. The build self-check now records the structure it built, and demolish check G
removes that genuinely built, registered structure through the production owner gate
(`TryDemolishTarget`). `Tools/build-tools/demolition_restart_test.ps1` then proves the removal
lives in persisted world state:

```
== RUN 1: build, let it save, then demolish a real structure ==
   demolition self-check completed: True
   boot restored: 25
   demolish check G passed: True
   demolish self-check complete - 3 passed, 0 failed.
   saved after demolition: 26 (expected boot+1 = 26)
== RUN 2: a fresh server must not restore the demolished structure ==
   LF World: restored 26 structure(s) from the world document (seq 1132).

== RESULT ==
  [PASS] Owner demolished a genuinely built structure (check G).
  [PASS] World save after demolition counted 26 structure(s) (boot 25 + 1).
  [PASS] Fresh server restored 26 structure(s); the demolished building did not come back.
```

Run 1 builds two structures (authority check 7's and the build self-check's) and removes one, so
the live set is boot + 1. A fresh process restored that count, not boot + 2: the demolished
building did not return. The original `world_restart_test.ps1` was also re-run and passed
(saved 28, restored 28).

## Client-originated ServerDemolish over the wire (two real clients)

The direct self-check never exercised the RPC path. The autotest now chains a demolition wire
probe after the existing harvest probe: the server spawns a completed structure owned by the
remote client's character id and aims that client's pawn at it; the client fires the real
`DemolishStructure()` (which sends `ServerDemolish`); the server decides pass/fail from whether
its own probe structure was actually destroyed.

`multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 70`, report
`Documentation/AUDITS/2026-12-27-demolish-wire-2client.md`:

```
[PASS] Clients connected: 2 'Join succeeded' event(s) on the server for 2 client(s)
[PASS] Server authority checks: 7 passed, 0 failed
[PASS] Client->server RPC (KI-008): RPC probe PASS - client-originated ServerInteract produced an authoritative harvest
[PASS] Client->server demolish RPC: demolish probe PASS - client-originated ServerDemolish destroyed the probe structure
```

Server log:

```
demolish probe armed for pawn 'LivingFrontierCharacter_2147482085': probe structure 'demolish_wire_probe' at V(X=12031.15, Y=2090.13, Z=170.00) owned by 'char_Krishna-368499484FA2'.
demolish probe PASS - a client-originated ServerDemolish destroyed the probe structure.
```

Client log (one of the two remote clients):

```
LFAutoTest CLIENT: demolish probe firing DemolishStructure() shot 1 (net mode 3).
LFAutoTest CLIENT: demolish probe firing DemolishStructure() shot 2 (net mode 3).
LFAutoTest CLIENT: demolish probe firing DemolishStructure() shot 3 (net mode 3).
LFAutoTest CLIENT: demolish probe firing DemolishStructure() shot 4 (net mode 3).
```

The probe is chained only after the harvest RPC probe succeeds, so a single broken wire cannot be
double-counted as two failures.

## Limits, stated plainly

- Only owner demolition exists. Abandoned buildings remain permanent; administrative removal is
  not implemented.
- `StructureCount` is decremented; a settlement with zero structures is intentionally kept (its
  anchor still marks claimed ground).
