# World persistence — structures survive a server restart (2026-12-27)

Companion to the backend proof in commit `8462812` (`Tests/Integration/nakama_world_smoke.mjs`,
17/17, `WORLD_RESTART_SURVIVAL: PASS`). That suite proved the **backend** stores and returns a
world document. This document records the **game client** actually using it, which was the half
that did not exist: `lf_save_world` / `lf_load_world` had no caller, so structures were written by
nothing and read by nothing.

## What was added

- `LFSettlementRegistry::LoadWorld()` — authenticates as a server-owned world account on begin
  play and pulls the world document. Re-entry guarded, so a second load cannot apply the same
  structures twice.
- `LFSettlementRegistry::RestoreStructure()` — rebuilds each stored structure and re-registers its
  territory, so the founder-only rule survives a restart rather than letting anyone build inside
  every existing settlement afterwards.
- `LFSettlementRegistry::RequestWorldSave()` — a **debounced** save triggered whenever a structure
  founds or joins a settlement, collapsing a building session into one storage write instead of
  one per placement.
- `Tools/build-tools/world_restart_test.ps1` — a reproducible two-process restart test.

## Why the guards matter

- **Saving is gated on a successful load** (`bWorldLoaded`). A failed read followed by a write
  would replace a real world with an empty one.
- **Saving is suppressed while restoring** (`bRestoringWorld`), because `RegisterStructure` is how
  a rebuilt building rejoins its settlement and that requests a save. Without it, loading would
  write the world straight back, and a partial load would persist a truncated world.
- **The guard had to be cleared on every path.** Set and never cleared, it would have silently
  disabled all future saving after the first load — a bug that produces no error, only a world
  that quietly stops persisting.

## Evidence

Build and cook:

```
Build.bat LivingFrontier Win64 Development   Result: Succeeded
RunUAT BuildCookRun -cook -nocompile ...     BUILD SUCCESSFUL
```

`Tools/build-tools/world_restart_test.ps1`, verbatim:

```
== RUN 1: build a structure, let it save ==
   structure built: True
   waiting for the debounced world save...
   save: LF World: saved 6 structure(s).
== RUN 2: fresh server must restore it ==
   LF World: restored 6 structure(s) from the world document (seq 1107).

== RESULT ==
  [PASS] Structures survived a server restart: 6 restored.
```

Run 1 added a structure through the production build transaction (authority check 7) and the whole
live set was written. Run 1's process was then killed, and a **separate** process read the document
and rebuilt every stored structure — which is the actual restart claim.

Saved and restored agree at 6, which is the point: each save rewrites the full live set, so the
count is "everything currently built", not "everything ever built". Structures accumulated across
earlier test runs are still there and are still restored.

## A first run of this test reported a wrong number

The first version of this test quoted `saved 1 structure(s)` and `restored 2`. Both figures were
misleading, and the reason matters:

`SaveWorld` logged `RestoredStructureCount` — how many structures had been rebuilt **at load** —
rather than how many entries it had just serialised. So a run that added a building still printed
the pre-existing count, and the single line an operator would read as proof of persistence was
wrong by exactly the thing being tested. That counter also drifts in the opposite direction on a
cold start, where nothing was restored and a successful first save would have reported zero.

Fixed to log `Entries.Num()` (the count actually written), and the backend's own acceptance is
logged separately as `save accepted by backend (seq N)`. The numbers above come from the corrected
build. The earlier figures are recorded here rather than quietly replaced, because a test that
reports the wrong number is a finding in its own right.

## Defects fixed to reach this point

- A duplicate `FLFNakamaStructure` definition (UnrealHeaderTool rejects two structs with one name).
  The surviving definition matches the backend's `validateWorld()` contract.
- `LFGameplay` had no `Json` module dependency, so `FJsonValue` / `FJsonSerializer` were 44
  unresolved externals at link — which reads like a logic error but is purely a missing module.
- `LoadWorld` was declared in the header but never defined (its body had been inlined into
  `BeginPlay`).
- The restore guard was set but never cleared (see above).

## Limits — still true

- **Nothing removes a structure from the document.** There is no demolition, so the document only
  grows; a structure destroyed by any future mechanic would linger until the next full save from a
  process that no longer has it.
- **The 512-structure cap is enforced only at the backend.** A world at the cap would have its
  whole document rejected (`structures_too_large`), and the client has no partial-write fallback —
  it would log a failed save and keep the world in memory.
- **No corrupted-document recovery test exists.** A malformed world document causes the load to be
  skipped with a warning and saving to stay disabled, which is safe but leaves the world
  non-persistent until an operator intervenes.
- **Single region, single server.** Two servers pointed at one backend would each load the world
  and write their own full view of it under compare-and-swap, so the second writer would lose.
  Regional handoff is not implemented and is not claimed.
