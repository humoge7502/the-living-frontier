# 2026-12-27 — KI-024 root cause and fix: 100x collision hulls on imported art

## Symptom (recurring, unexplained since 2026-12-26)

In the 2-client harness every joining client's pawn began at Z ~ 96,900 (X=Y=0) and the
server's out-of-world recovery teleported it to Z=150 half a second later.

```
LF pawn spawn: 'LivingFrontierCharacter_...' at V(Z=96921.54) (authority=1, local=0)   <- remote client
LF pawn spawn: 'LivingFrontierCharacter_...' at V(Z=250.00)   (authority=1, local=1)   <- host, fine
LF recovered pawn '...' from out-of-world position V(Z=96890.73) -> V(Z=150.00)
```

## Diagnosis (log chain)

1. `Tools/probe_playerstart.py` (headless editor Python, writes to `Game/Saved/probe_playerstart.txt`)
   dumped the map: 6 actors; `PlayerStart_0` / label `LF_PlayerStart` at **(0,0,250), yaw 35**.
   The PlayerStart is NOT the cause; the Z>20000 clamp never fires.
2. The first diagnostic added to `ALivingFrontierGameMode::ChoosePlayerStart_Implementation`:
   the engine chose `PlayerStart_0 at V(Z=250.00)`, then `EncroachingBlockingGeometry` reported
   `encroaching=1 adjust=V(X=-17637.67, Y=-4754.10, Z=96671.54)` with `overlap count=67`.
   250 + 96,671.54 = **96,921.54** — exactly the Z at which the pawn's BeginPlay ran.
   The displacement is the engine's own depenetration (`FindTeleportSpot`), not our code.
3. The overlapping actors were `SM_AlienTree` / `SM_Rock` actors *scattered across the basin*:
   `StaticMeshActor_2147482273` origin (1568, 1042, 147) extent ~115x96x163 — far from the
   spawn — yet reported as overlapping it. Their render bounds are normal.
4. `LF spawn diag collision box` printed the actual BodySetup aggregate AABB:
   `SM_AlienTree min=(-10065.18, -7800.10, -712.87) max=(11145.60, 7800.10, 34116.10)`
   against render bounds ~(-100..111, -78..78, -7..341). **The auto-generated convex collision
   from the FBX import is 100x the render mesh** (the FBX unit factor). The first joining
   client triggered the adjustment; the host was fine only because it spawned at tick 0, before
   `ALFBlockoutGenerator` built the scenery.

## Fix

- `Art/Source/fix_collision.py` — for the seven `/Game/Art/Meshes/SM_*` assets: remove the bad
  convex collision and add a simple BOX collision derived from the render bounds (correct scale).
  Ran headless; log: `[LFCollision] SM_AlienTree: simple_collision 0 -> 1 ... saved=True` (x7).
- `Art/Source/import_assets.py` — the same rebuild now runs after every import, so a re-import
  cannot reintroduce the defect.
- Assets recooked (`Game/Saved/Cooked/.../Content/Art/Meshes/SM_*.uasset` refreshed).

### Result (server log, 2-client harness)

```
LF spawn: 'LFPlayerController_...' -> 'PlayerStart_0' at V(Z=250.00)
LF pawn spawn: 'LivingFrontierCharacter_...' at V(Z=250.00) (authority=1, local=1)   host
LF pawn spawn: 'LivingFrontierCharacter_...' at V(X=-116.32, Y=-81.45, Z=250.00)    client   <- was Z=96,921
```
No `LF recovered pawn` at join. Two consecutive 70 s harness runs: **Verdict: all checks passed**
(13/13): `2026-12-27-spawn-fallback2-70s.md`, `2026-12-27-spawn-fallback3-70s.md`.

## Follow-on defects found while fixing (all fixed in the same change)

1. **Duplicate structure records in the world document.** The developer authority self-check
   builds a probe structure at (81.9, 57.4, 300) on every harness run and it is persisted. By
   2026-12-27 the `lf_world` document held **66 records near the spawn, 59 of them the same id
   `struct_82_57_300`** (67 total). Restoring all copies piled overlapping structures on the
   PlayerStart. `ALFSettlementRegistry` now dedupes by structure id on load and on save:
   `LF World: skipped 63 duplicate structure record(s) by id while restoring; ... restored 4
   structure(s)` — a subsequent save writes the deduplicated set (DB now shows 4 structures,
   seq 1247).
2. **No spawn when the PlayerStart is occupied.** With the hulls fixed, the single probe
   structure at (82,57,300) still overlaps the spawn; `Super::ChoosePlayerStart_Implementation`
   returned `None` ("Couldn't spawn Pawn"), leaving the joining client with no pawn
   (`ChoosePlayerStart ... -> 'None'`, 2 of 2 clients missing). `ChoosePlayerStart_Implementation`
   now falls back to the nearest free spot around the map's PlayerStart (ring search, capsule
   tested with `EncroachingBlockingGeometry`) and returns a transient `ATargetPoint` there.
   (A first attempt moved the static PlayerStart actor with `SetActorLocation`, which is a
   no-op for static mobility — the log read Z=250 again and the client still got no pawn; the
   TargetPoint version is what is committed.) The fallback did not need to fire in the two
   final passing runs (Super returned PlayerStart_0, with a small depenetration to (-116,-81,250)).
3. **Persisted-position guard.** `ApplyDocumentToOwner` used to teleport the pawn to any stored
   position unvalidated. `ALivingFrontierCharacter::IsPositionInPlayableWorld` now rejects
   non-finite / out-of-bounds Z on both restore and save; self-check logs
   `LF position guard self-check: PASS (in-bounds=1 high-rejected=1 low-rejected=1 nonfinite-rejected=1)`.
   (Current DB: 91 character docs, max stored Z 370 - the poison route was not active, this is defence.)
4. **New characters were not persisted until their first action.** The trade wire probe now
   offered from a freshly joined client to the *other* client whose character had no backend row
   yet (`offer failed: character_not_found: both characters must exist`). A new character now
   calls `MarkDirty()` right after a successful load so the initial document is saved through
   the normal debounce path.

## Limits / not claimed

- The exact upstream cause of the 100x hull (FBX import unit scale) was not fixed in the FBX
  pipeline; the collision is rebuilt from the correct render bounds after import instead.
- Collision is a simple box per mesh, not a fitted hull. Fine for the blockout kit; not a claim
  about production art collision.
- No visual or input-driven verification was possible in this environment (`-nullrhi -nosound`).
- The TargetPoint fallback path was exercised only by the earlier failing configuration
  (where SetActorLocation was a no-op) - not by a passing run; treat it as untested-safe hedge.
