# Blender element inspection — 29 world FBX, structured facts (T-256) — 2026-01-01

Run per `blender-motion-state-inspection`: headless Blender 5.3 imported every
`Art/Source/fbx/*.fbx` and reported mesh counts, armatures, verts/tris, world bbox (metres),
ground rest, material slots. Raw data: `.git/fbx_facts_t255.jsonl` (script
`inspect` in scratch: `lf_fbx_facts_t255.py`). No files in the repo were modified by the run.

## Scene inventory (facts)

- 29 FBX, **0 armatures** in any file — `SM_Explorer`, `SM_Grazer`, `SM_Predator` are static
  meshes: there is no rig, no skin weights, no animation clip anywhere in the art source.
- Total 143,302 tris, of which terrain 115,200 and distant mountains 3,744 → **24,358 tris for
  every prop, building, creature, tree and crystal combined**.
- Material slots per asset: 1–4.

## Dimensions and grounding (metres)

| Element | tris | size (x,y,z) m | zmin | reads |
|---|---:|---|---:|---|
| SM_Explorer (player) | 1,768 | 0.92 × 0.59 × 1.94 | 0.00 | human-scale, grounded |
| SM_Grazer | 2,420 | 0.81 × 2.15 × 1.40 | 0.00 | grounded |
| SM_Predator | 1,552 | 0.79 × 2.31 × 1.50 | +0.01 | grounded |
| SM_AlienTree | 962 | 7.27 × 7.78 × 6.00 | −0.11 | rooted |
| SM_SpireTree | 498 | 4.76 × 4.84 × 8.88 | −0.09 | rooted |
| SM_Shrub | 212 | 3.94 × 3.45 × 1.19 | −0.05 | rooted |
| SM_HeroCrystalSpire | 2,146 | 12.38 × 10.59 × 20.09 | −2.21 | embedded 2.2 m |
| SM_FerriteCluster | 912 | 1.95 × 1.78 × 3.20 | −0.23 | embedded |
| SM_AetherBeacon | 288 | 1.96 × 1.96 × 8.14 | −4.00 | embedded 4 m |
| SM_HabitatPod | 268 | 4.32 × 4.41 × 3.72 | −1.50 | embedded |
| SM_VendorTerminal | 96 | 1.20 × 0.72 × 1.82 | 0.00 | grounded |
| SM_Workbench | 176 | 1.40 × 0.80 × 1.60 | 0.00 | grounded |
| SM_RuinPillar | 120 | 1.15 × 1.15 × 3.94 | 0.00 | grounded |
| SM_Monolith | 24 | 1.75 × 0.95 × 4.92 | 0.00 | grounded |
| SM_AlienRuinArch | 240 | 11.11 × 4.34 × 8.37 | −0.80 | embedded |
| SM_HangingVineArch | 1,330 | 15.82 × 3.07 × 7.42 | −1.25 | embedded |
| SM_CliffWall | 1,920 | 34.79 × 15.17 × 27.16 | −3.50 | embedded |
| SM_Rock / SM_RockOutcrop / SM_ShoreRocks | 1,920 / 2,560 / 800 | 2.7 / 5.9 / 6.0 wide | −0.25…−0.45 | embedded |
| SM_FallenLog | 748 | 6.17 × 1.28 × 1.16 | −0.26 | embedded |
| SM_GrasTuft / SM_BioFlora | 40 / 824 | 1.06 / 1.79 wide | −0.03 / −0.05 | rooted |
| SM_WaterPlane | 320 | 61.92 × 56.12 × 0.00 | 0.00 | flat at z=0 |
| SM_StarDome | 2,208 | 2.00 radius (x700 in level) | −1.00 | sky dome |
| SM_BasinTerrain | 115,200 | 960 × 960 × 112.4 | −0.70 | heightfield |

Grounding is consistent: buildings/rocks/crystals deliberately sink 0.2–4 m into the terrain
(no floating set-pieces found); creatures and the player mesh rest at z = 0.

## Verdict against the "achieve reality" target

- **Pass:** scale is real-world metric and consistent (1.94 m person, 2.2 m quadruped, 8–20 m
  trees/crystal spire, 960 m terrain); accommodation/grounding is deliberate; UVs/materials exist
  on every asset.
- **Fail 1 — no rigs/animation (directive §4.5).** Zero armatures in the art source means the
  player and creatures cannot have locomotion, idles, feeding, threat or damage reactions; they
  are static meshes moved by code. "Do not present static meshes as finished animated creatures"
  is not met.
- **Fail 2 — geometry density far below the target fidelity.** A hero character at 1.8k tris and
  rocks at ~2k tris cannot read as realistic; the "crystals: detailed geological formations, not
  cartoon primitives" target has 912 (ferrite) / 2,146 (hero spire) tris — silhouettes will stay
  faceted primitives. Reference-class hero characters are 15–50k tris; hero props/rocks 10–60k;
  foliage cards need alpha-tested frond geometry (current leaf/grass assets are 40–824 tris).
- **Fail 3 — facing axis not recorded.** No clip/root motion exists, so facing could not be
  inferred from motion; the skill's rule (do not assume +Y/−Y facing) stands — the generator
  places meshes with explicit yaw so in-game facing is by convention, not by asset fact.
- **Missing for atmosphere:** no cloud/weather geometry in the FBX set (weather is code/particles
  only), no LOD meshes, no collision proxies authored (collision is generated at import).

## Required fixes (ordered)

1. Rig + skin `SM_Explorer`, `SM_Grazer`, `SM_Predator`; author idle/walk/feed/threat/reaction
   clips (or code-driven procedural animation with verified bone state via this same inspector).
2. Raise density: hero char ≥ 15k tris, creatures ≥ 8k, rocks/outcrops ≥ 8k, hero crystal spire
   ≥ 20k with stratification/fracture detail, foliage with layered alpha cards.
3. Record facing/forward convention per asset in the generator (bbox or explicit forward vector
   exported as metadata) so placement and future animation agree.
4. Re-run this inspector after each asset change and keep the table above as the baseline.
