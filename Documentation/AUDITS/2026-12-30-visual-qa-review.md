# Visual QA review of the T-195 environment pass — 2026-12-30

First image-based review of the `-lfvisualqa` capture set (the previous rounds only recorded
pixel statistics; no one had looked at the frames). Reviewed: the five 1280×720 packaged shots in
`Dist/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_01..05_*.png` (2026-12-30 14:43), i.e.
the world **after** T-195 (sky atmosphere, 960 m crater-basin terrain, 768 px regolith textures
from the second pass, forked tree / multi-lobe rock meshes) and T-199 (package refresh).

Verdict: a large step up from the black-sky blockout, but still stylized early-prototype art
(≈5–6/10). Two kinds of problems: the QA capture itself, and the art.

## A. QA capture defects (fix these first — they block honest review)

1. **Letterboxing.** Every PNG has thick solid-black bars top and bottom; the active render is a
   wide strip in the middle and foreground props are cut by the lower bar (01: a tree; 02: the
   foreground trees; 04: a tree at the lower left). Overall frame ~4:3-ish canvas with a ~2:1
   render strip. Cause not investigated (window/viewport aspect vs the screenshot request or the
   `SetViewTargetWithBlend` camera). Art review is reviewing a cropped frame.
2. **No HUD in any capture.** `ALFVisualCapture` calls `RequestScreenshot(Name, bShowUI=false)`, so
   the HUD, prompts, objectives, toasts and panels have never appeared in a screenshot. Probes
   only call open/close APIs — the UI is unverified visually.
   -> record as KI-044. Add a HUD-on gameplay shot (bShowUI=true) to the QA set, and fix the
   aspect so the full frame is rendered.

## B. Per-shot notes

### 01_spawn_ground (ground-level player view at spawn)
- Character readable from behind (white/grey suit, helmet, amber item in hand); two large
  **untextured white/grey boxes** (the two Frontier Supply kiosks) flank the workbench — they read
  as placeholder grayboxes and dominate the first frame a player sees.
- Sky is now a proper blue gradient (was pure black) — big improvement. Rolling tan hills behind.
- Ground texture is a low-detail brown mottle; the background hills show an obvious repeating
  grid/checkerboard tiling pattern.
- Lighting flat midday; shadows faint/short; objects look pasted (weak contact shading).
- Trees tiny relative to the character; crystals pink and glowing; scale reads toy-like.

### 02_basin_wide (elevated three-quarter)
- Basin reads as a bowl with slopes left/right; sky only a sliver at the top centre.
- **Severe texture tiling** — the regolith pattern repeats in a converging diamond grid across
  the whole mid-ground.
- **Shadows crushed to near black** with no ambient fill/softness; no aerial perspective (far
  trees/spires as saturated as near ones).
- White/pink spires + pale rocks + mint trees + tan ground = clashing uncalibrated palette;
  no clear focal hierarchy (the tiny workbench cluster is the only structure).
- Trees/rocks scattered uniformly rather than clustered.

### 03_ferrite_close (crystal close-up)
- Crystals are upright white/cyan cones: **clipped to flat white**, no facets, no translucent or
  refractive cue; they read as emissive paper/ice spikes rather than crystal.
- Distant crystals collapse to white blobs; aliasing on thin shapes.
- The big foreground canopy is cut by the top black bar; its shadow is a **detached dark oval**
  (stretched cap shadow with a thin trunk-shadow line) — weak grounding.
- Pale beige trunk-base collar reads like a geometry seam.
- Ground: coarse blotchy noise, perspective smearing, repetitive.

### 04_scenery_line (tree/rock line)
- Trees read as **mushroom stamps** (same teal dome + dark stem; only rotation/scale vary); rocks
  are repeated smooth blobs; distribution uniform.
- Grazers visible left-midground as pale beige quadrupeds (read as simple sheep/dog shapes).
- **Two bright cyan/white squares float in mid-air above the central structure** — no support, no
  shadow: an unidentified artifact (marker/prop?) to investigate (KI-045 f).
- Background hills smooth and sinusoidal, same material as foreground; no haze.
- Thin props alias at distance.

### 05_from_range (looking back from range)
- High wide shot: big empty textured foreground, small central scatter (too small to anchor),
  uniform dune ridge on the skyline; **no visible fog/aerial perspective** even though the map has
  a volumetric fog actor (check density/start distance or distance shading in M_Terrain).
- Sky a flat pale band, no sun disc/clouds; skyline cuts hard against it.
- Some tiny props look hovering at this distance (no contact shadow).

## C. Prioritized fix list (suggested for the next art pass)

| Pri | Issue | Suggested action |
|---|---|---|
| P1 | Letterboxed captures + no HUD shot | Fix capture aspect; add HUD-on shot (KI-044) |
| P1 | Terrain tiling (KI-043) | Two-scale material: large macro-noise tint + detail normal, distance blend, triplanar or slope rock blend on the rim; raise anisotropy |
| P1 | Crushed shadows / flat light | Raise skylight fill / indirect; soften sun (source angle), enable contact shadows or AO; moderate exposure |
| P1 | Crystals overexposed | Lower emissive + bloom, add facet normal contrast / darker core, keep a controlled glow rim |
| P1 | Kiosks are plain boxes | Author simple vendor-terminal meshes (screen panel + trim light) or at least a dark metal material + emissive strip |
| P2 | Atmospheric depth | Visible distance haze (fog density/height falloff) and slight desaturation with distance |
| P2 | Tree silhouette repetition | 2–3 variants / canopy clusters; ground-trace placement on slopes; cluster distribution |
| P2 | Floating cyan squares (shot 04) | Identify the actor at that spot and fix/remove |
| P3 | Anti-aliasing | TSR/TAA settings for thin geometry; mips on micro-detail |

## Limits

- Judged from five static 1280×720 letterboxed captures with no HUD and no animation; lighting in
  motion (day cycle), shadow quality, texture shimmer in motion, and real-renderer frame time were
  not assessed. No human player pass.
