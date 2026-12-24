# ART BIBLE — photorealism discipline

Goal: one small environment that looks extraordinary beats a huge mediocre one. Photorealism =
consistent asset quality, lighting, materials, animation, composition and performance — not just
"Nanite + Lumen enabled".

## Pipeline (every asset)
Concept/reference → Blender model → retopo/UV → PBR texturing → rig/animation → UE import →
in-game visual QA → optimization (LOD/Nanite suitability, texture/draw budgets, GPU profile).

## Acceptance per asset
Correct physical scale · PBR (base/roughness/normal/displacement correct) · proper collision ·
LOD/Nanite fit · texture-memory budget · streaming behaviour · measured perf cost ·
licence metadata recorded (ASSET_LICENCES.md) · screenshot review *in the actual level lighting*.

## Sources (licence-verified only)
Fab (check per-asset licence) · Poly Haven CC0 · ambientCG CC0 · Mixamo (terms) · MetaHuman ·
original Blender work. **Never** ripped/copied game assets, unlicensed textures/music, or scraped commercial media.

## Phase 1 environment bar
Detailed terrain/rock · believable vegetation distribution (PCG) · water+shoreline · volumetric
atmosphere where affordable · dynamic time-of-day · weather transitions · quality creature animation ·
spatial audio ambience · cinematic composition. Scalability profiles differ per platform — no identical-graphics promises.
