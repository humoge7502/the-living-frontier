# Settlement registry + anti-griefing rule (2026-12-27) — IMPLEMENTED, NOT YET VERIFIED

## Status: compiled clean, NOT yet run

This is deliberately not filed as verified work. The build could not be completed because
another agent is mid-refactor in `LivingFrontierCharacter.*` (declaring `Scan`,
`TryScanTarget`, `TraceScannableTarget`, `RecordDiscovery`, `HasDiscovered`,
`OnRep_Discoveries` without implementations), so the `LFGameplay` module fails at **link**
with 8 unresolved externals. None of them are in the files below.

Evidence that my code is clean, from the UBT log of that failed build:

```
[10/19] Compile [x64] LFSettlementRegistry.cpp
[11/19] Compile [x64] LFStructure.cpp
...
error LNK1120: 8 unresolved externals   <- all ALivingFrontierCharacter::Scan/Discovery members
```

`LFSettlementRegistry.cpp` and `LFStructure.cpp` produced no errors and no warnings; the module
died at link on another agent's symbols. Check 8 below is therefore **written but never
executed**, and must not be reported as passing.

## What was added

- `ALFSettlementRegistry` (`Public/LFSettlementRegistry.h`, `Private/LFSettlementRegistry.cpp`) —
  server-side territory record. Each settlement has an anchor, a founder, and a structure count.
- `ALFStructure::TryCompleteConstruction` now consults the registry **before** charging, and
  registers the structure **after** a successful build.
- Authority check 8 in `LFAutoTestReporter` — asserts the founder may build in their own
  settlement while a different builder is refused.

## The rule being enforced

Before this, any player could place a structure anywhere they could afford, including inside
another player's base — there was no concept of "someone else's settlement", so anti-griefing
was impossible by construction.

Now: the first structure on unclaimed ground founds a settlement around itself. Inside that
radius (2,500 cm) only the founder may build. An outsider is refused, and — because the check
runs before `RemoveResource` — is charged nothing for the attempt.

Deliberate limits, so this is not mistaken for a finished permission system:

- **One role: founder.** No invited members, no guilds, no transferable ownership, no
  per-building permissions. A shared-permission model was not faked.
- **Membership is by proximity only.** There is no invite or join flow.
- **Settlements are not persisted.** The registry is in-memory; a restart forgets every
  settlement and every structure (KI-020).
- **Ownership is keyed on player name**, not a stable account or character id. Two players with
  the same display name would collide. This is acceptable for a dev slice and is not acceptable
  for release; it needs a real character id before persistence or sharding.
- **No demolition, no destruction rules** — nothing can be destroyed yet, so "unauthorised
  destruction" is vacuously prevented rather than enforced.

## What proving check 8 will require

1. The other agent's `LivingFrontierCharacter` refactor links.
2. Rebuild `LivingFrontierEditor` and `LivingFrontier` (monolithic), then cook.
3. Run `multiplayer_harness.ps1 -ClientCount 2` and confirm the server log contains:
   ```
   authority check 8 pass - settlement '<id>' owned by '<name>'; founder may build, an intruder is refused.
   ```
   and `authority self-check complete - 7 passed, 0 failed.`

Until that line exists, check 8 is unproven.
