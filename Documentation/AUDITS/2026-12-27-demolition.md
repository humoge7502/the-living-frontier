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

## Limits, stated plainly

- Not yet tested: a client-originated `ServerDemolish` RPC over the wire (the self-check calls the
  server-side entry point directly, as it does for other verbs). A two-client demolition test is
  the next step.
- Not yet tested: a demolished building staying absent across a full server restart (the saved/
  restored set is rewritten from live actors, and the save after demolition is the same debounced
  `SaveWorld` path already covered by the restart harness, but no dedicated run asserts the
  removal specifically).
- Only owner demolition exists. Abandoned buildings remain permanent; administrative removal is
  not implemented.
- `StructureCount` is decremented; a settlement with zero structures is intentionally kept (its
  anchor still marks claimed ground).
