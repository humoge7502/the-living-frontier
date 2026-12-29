# ASSET LICENCES

Every imported asset gets a row here BEFORE it enters the project: name - source - licence -
creator - date - restrictions. No row = no import.

## Original generated art (2026-12-26)

Every mesh and material below is authored from primitives by this repository's own script
`Art/Source/generate_assets.py` and imported by `Art/Source/import_assets.py`. No third-party
asset, texture, scan or model was downloaded or copied, so there are no upstream licence terms
and no attribution obligations. The generated set is original work owned by the project.

Regenerate the source at any time (deterministic seed 20261226):

    "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --python Art/Source/generate_assets.py
    UnrealEditor-Cmd.exe Game/LivingFrontier.uproject -ExecutePythonScript="Art/Source/import_assets.py" -unattended -nullrhi

| Asset | Source | Licence | Creator | Date | Notes |
|---|---|---|---|---|---|
| SM_Explorer | generate_assets.py (procedural) | Original work, project-owned | This project | 2026-12-26 | 512 tris, 190cm tall |
| SM_Grazer | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | 576 tris |
| SM_Predator | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | 416 tris |
| SM_FerriteCluster | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | 140 tris |
| SM_Rock | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | 320 tris |
| SM_AlienTree | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | 348 tris |
| SM_Workbench | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | 176 tris |
| M_Explorer_Suit / _Under / _Visor | generate_assets.py (Principled BSDF) | Original work, project-owned | This project | 2026-12-26 | 3 slots on SM_Explorer |
| M_Grazer_Chitin / _Belly / _Glow | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | Glow is emissive |
| M_Predator_Plate / _Hide / _Eye | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | Eye is emissive |
| M_Ferrite_Crystal / _Rock | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | Crystal is emissive |
| M_Rock_Stone | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | |
| M_Tree_Bark / _Canopy | generate_assets.py | Original work, project-owned | This project | 2026-12-26 | |

Engine content used (shipped with Unreal Engine, no separate licence): `/Engine/BasicShapes/*`
remains as a *fallback* only, for when an authored mesh fails to load.

## Not yet covered

- Textures: none yet. The generated materials are flat-colour Principled BSDFs with no maps.
  Any future texture must be generated in-house or be CC0 with a recorded source URL.
- Audio: **thirteen original synthesized WAVs** (44.1 kHz mono 16-bit) produced by the project's own `Art/Source/generate_audio.py` (pure Python standard library: sine partials, noise bursts, envelopes, no samples, no third-party libraries), imported through `Art/Source/import_audio.py` into `/Game/Audio`: `S_ScanPing`, `S_DiscoveryChime`, `S_Denied`, `S_Harvest`, `S_Build`, `S_Hurt`, `S_Craft`, `S_Footstep`, `S_GrazerCall`, `S_PredatorGrowl`, `S_UI`, `S_Music`, `S_Ambience` (the ambience loops; 12 s seamless; `S_Music` is a 32 s four-chord pad loop that also loops). Provenance: original work, project-owned. Music is the single original synthesized S_Music loop (no dynamic music); UI feedback is the single S_UI tick played on panel open/close (S_Footstep is a single surface-neutral footstep; S_GrazerCall / S_PredatorGrowl are the grazer alarm call and the predator growl); true spatial (3D attenuation) audio is not implemented - creature voices use a manual distance falloff.
- Animation: none yet; creatures are posed static meshes, not skinned (Phase 13).

Approved source types: original work - CC0 (Poly Haven, ambientCG) - Fab free/commercial **with verified licence** - Mixamo (check terms) - MetaHuman (Epic terms). Anything else needs owner approval.
