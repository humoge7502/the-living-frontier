# 2026-12-27 — Imported art meshes verified in the cooked game (T-022)

This closes the open question on T-022: the authored meshes are not only present under
`Game/Content/Art/Meshes` and not only loaded by the editor — the cooked executable actually
assigns them to the shipped actors.

## 1. The asset verifier passes (editor)

Command (headless, writes to the editor's saved log, not stdout):

```
UnrealEditor-Cmd.exe Game/LivingFrontier.uproject \
  -ExecutePythonScript=Art/Source/verify_assets.py -unattended -nop4 -nosplash -nullrhi
```

`Game/Saved/Logs/LivingFrontier.log` reports:

```
[LFVerify] OK SM_Explorer:       lods=1 tris=512 extent=(42.0,28.0,94.9)cm materials=3
[LFVerify] OK SM_Grazer:         lods=1 tris=576 extent=(37.4,92.9,66.5)cm materials=3
[LFVerify] OK SM_Predator:       lods=1 tris=416 extent=(37.5,85.3,73.8)cm materials=3
[LFVerify] OK SM_FerriteCluster: lods=1 tris=140 extent=(56.6,60.0,109.6)cm materials=1
[LFVerify] OK SM_Rock:           lods=1 tris=320 extent=(102.6,87.3,66.1)cm materials=1
[LFVerify] OK SM_AlienTree:      lods=1 tris=348 extent=(106.1,78.0,174.1)cm materials=2
[LFVerify] OK SM_Workbench:      lods=1 tris=176 extent=(70.0,40.0,80.0)cm materials=2
[LFVerify] folder contains 23 assets: ...
[LFVerify] PASS: all 7 meshes load as StaticMesh
```

Note for future runs: `unreal.log` does **not** reach stdout — the lines are only in the editor's
saved log. An earlier attempt to grep stdout looked like a silent no-op.

## 2. The cooked build contains them

`Game/Saved/Cooked/Windows/LivingFrontier/Content/Art/Meshes/` contains all seven
`SM_*.uasset` files (Explorer, Grazer, Predator, FerriteCluster, Rock, AlienTree, Workbench) plus
their `.uexp` and the 16 `M_*` material assets.

## 3. The cooked game assigns them

Ran the shipped executable against the cooked map:

```
LivingFrontier.exe /Game/Maps/LandingBasin -nullrhi -unattended -nop4 -nosplash -windowed
```

* **Species (AI).** The run spawned 4 grazers and 1 predator, and logged **zero**
  `could not load species mesh` warnings. That warning is the explicit fallback path in
  `LFCreature::BeginPlay`; its absence means both species loaded their authored mesh.
* **Player.** `ALivingFrontierCharacter::BeginPlay` now logs which mesh the body component
  actually resolved to (added this round; the constructor used to make the choice silently and
  fall back to a cube):

  ```
  LogLFGameplay: Display: LF BodyMesh: 'BlockoutMesh' resolved to 'SM_Explorer' (0 tris).
  ```

  The name is the authored explorer mesh, so the player is not the cube fallback. (The `0 tris`
  is a runtime query artefact under `-nullrhi`; the verifier reported 512 triangles for the same
  asset in the editor. The name is the evidence that matters here.)

## Limits / what is not claimed

* The verifier checks the seven `SM_*` meshes listed above. It does not assert visual quality,
  and these are generated placeholder-quality meshes, not production art.
* Player and creature assignment is observed directly. The other consumers (`LFBlockoutGenerator`
  rocks/trees, `LFWorkbench`, `LFResourceNode`, `LFDiscoverySite`) reference the same imported
  paths and the build contains them, but their mesh assignment is not separately logged.
* No performance claim (frame times) is made here; T-022 is about replacing blockout primitives
  with imported meshes.
