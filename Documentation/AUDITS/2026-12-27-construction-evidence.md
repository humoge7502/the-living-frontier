# Construction (build verb) — first verified implementation (2026-12-27)

Companion to the machine-written harness report `2026-12-27-build-verb-2client.md`.
This is the evidence for the "build" step of the gather → craft → **build** loop, which
previously had no implementation at all.

## What was added

- `ALFStructure` (`Game/Source/LFGameplay/Public/LFStructure.h`, `Private/LFStructure.cpp`) —
  a player-built structure. Server-authoritative: ownership and completion are replicated,
  and `TryCompleteConstruction` is a no-op without authority.
- `ALivingFrontierCharacter::BuildStructure()` / `FindBuildSite()` / `TryBuildAt()` plus a
  validated `ServerBuild` RPC. Bound to the **B** key in `Config/DefaultInput.ini`.
- Two new server authority checks (6 and 7) in `LFAutoTestReporter::RunAuthoritySelfCheck`.

## Design decisions worth recording

- **The RPC carries no coordinates.** A modified client cannot choose where its building lands;
  the server re-derives the site from the pawn's own transform. Same reasoning as
  `ServerInteract` re-tracing rather than trusting a client-named actor.
- **Cost is charged through `RemoveResource`**, the same server-only gate that guards harvesting
  and crafting, so an under-resourced or client-driven build is refused by proven code rather
  than a second, parallel affordability implementation.
- **The affordability check runs before the spawn**, and `TryCompleteConstruction` refuses
  idempotently (a structure can only be paid for once), so a retried or duplicated RPC cannot
  double-charge and a failed build leaves no orphan actor.
- **Placement uses the pawn's facing, not the camera aim.** The server does not drive a remote
  pawn's camera boom, so using it would let the resolved site differ from what the player saw —
  exactly the class of bug behind KI-017.

## Evidence

Build and cook:

```
Build.bat LivingFrontierEditor Win64 Development   Result: Succeeded
Build.bat LivingFrontier Win64 Development         Result: Succeeded
RunUAT BuildCookRun -cook -nocompile -nopackage    BUILD SUCCESSFUL (0 errors, 0 warnings)
```

2 real clients against the listen server, 40 s:

```
[PASS] Clients connected             2 'Join succeeded' for 2 client(s)
[PASS] Server net driver bound       IpNetDriver listening on port 7777
[PASS] Server->client replication    client 1=tick 73, client 2=tick 73
[PASS] Server authority checks       6 passed, 0 failed
[PASS] Client inventory writes refused   2 of 2
[PASS] Client->server RPC (KI-008)   RPC probe PASS
```

The two new checks, verbatim from the server log:

```
LFAutoTest SERVER: authority check 6 pass - build refused with no resources held.
LFAutoTest SERVER: authority check 7 pass - build succeeded, 8 FerriteShard charged,
    structure 'LFStructure_2147482140' spawned.
LFAutoTest SERVER: authority self-check complete - 6 passed, 0 failed.
```

Check 6 is the meaningful one: it drains the cost resource first, so "refused" is not an
accident of the pawn happening to be poor. Check 7 grants exactly the cost and asserts both
that the structure exists **and** that the balance went to zero — a build that spawned without
charging would fail it.

## What this does NOT prove

- **Structures are not persisted.** They exist only for the life of the server process. A
  restart loses every building. This is the settlement half of KI-020 and is the next task.
- **No settlement registry.** Nothing groups structures, records a settlement's extent, or
  enforces permissions, so "shared construction" and anti-griefing rules do not exist yet.
- **No placement legality beyond range and cost** — no overlap check, no slope limit, no
  reserved-area rule. A player can currently place a structure anywhere within 400 cm that
  they can afford.
- The check runs on the host's own pawn, so it exercises the server-side gate but not the
  client→server `ServerBuild` wire path. `ServerInteract`'s wire path is proven (KI-008); the
  `ServerBuild` one is not, and should not be claimed.
