# KI-052 root cause: the star dome's box collider (T-253) — 2026-12-31

**Symptom (KI-052, first seen after the 18:39 art cook).** 2-client harness 20/30: the client
pawn was depenetrated to **Z ≈ 70,098** at spawn (`LF recovered pawn ... out-of-world position
V(Z=70098.35) -> V(Z=150.00)` repeated) and `LF ServerInteract ... resolved target
'StaticMeshActor_1' (StaticMeshActor)` instead of a resource node, so the RPC harvest probe failed
and eight chained gates never ran.

**Root cause.** The art pass added `SM_StarDome` (a 1 m-radius sphere representing the star
field) which `make_landing_basin.py` spawns as `LF_StarDome` with **actor scale ×700** (radius
700 m). `Art/Source/import_assets.py` rebuilds simple collision for every imported non-terrain
mesh as a BOX at its render bounds (KI-024 fix). For the dome that box is 2 m at mesh scale but
**scales with the actor to a 1,400 m cube centred on the origin** — every pawn inside the basin
overlaps it, the engine's spawn depenetration pushes the pawn to Z ≈ 70,000, and every
`ServerInteract` trace from inside the box hits the dome actor first.

**Fix (working tree, `Art/Source/import_assets.py`).** New `NO_COLLISION_ASSETS = {"SM_StarDome",
"SM_DustMote"}`; the collision rebuild loop now calls `remove_collisions(mesh)` and logs
`collision left EMPTY for <name> (sky/particle mesh, KI-052)` and `continue`s instead of adding
the BOX. (`SM_DustMote` is a 14 cm crossed-quad particle instanced by `LFWindDust`.)

## Verification so far

- Re-import (`-ExecutePythonScript=Art/Source/import_assets.py`, `.git/import_ki052.log`):
  exit 0, `SUMMARY: 15 meshes imported`, two `collision left EMPTY for ... (sky/particle mesh,
  KI-052)` lines; terrain still `COMPLEX_AS_SIMPLE for SM_BasinTerrain (ok=True, simple=0)`.
- Cook (`.git/cook_ki052.log`): exit 0, `Success - 0 error`, `SM_StarDome.uasset` re-cooked 19:17.
- Next 2-client harness (`.git/harness_ki052_fix.md`, 19:2x): **the Z ≈ 70,098 depenetration is
  gone** (no out-of-world-at-spawn lines) — but the run was **19/30** for a different, transient
  reason: the server logged **no `LFBlockoutGenerator: landing basin spawned ...` line at all**,
  `authority self-check skipped - no resource node in world`, `RPC probe skipped - no resource
  node has clear line of sight (0 considered, 0 occluded)`, and both pawns fell through to
  Z ≈ −2,900 (141 recoveries). `Game/Content/Maps/LandingBasin.umap` was rebuilt by the
  concurrent art pass at 18:57 and again at **19:19, during this harness run** — the cooked map
  from the 18:57 rebuild has no active blockout generator (no spawn pad, no nodes, no sites).
  That is the art-pass map rebuild in flight, not this fix.

## Status

- Star-dome fix: **implemented, re-imported, cooked; depenetration symptom gone**. The harness
  has **not** yet been re-run to a clean 30/30 on a settled art tree.
- KI-052 stays **open (art pass in flight)** until the concurrent map rebuild is finished and a
  2-client harness on a fresh cook returns to 30/30. The fix itself lives in
  `Art/Source/import_assets.py` (uncommitted with the art WIP; hunks staged in this commit only
  if partial staging succeeded) and in the re-imported `SM_StarDome` / `SM_DustMote` assets.
- If the generator is still missing after the art pass settles: check that the rebuilt
  `LandingBasin.umap` still contains the `LF_BlockoutGenerator` actor
  (`spawn("/Script/LFWorld.LFBlockoutGenerator", ...)` at `make_landing_basin.py` line ~610).
