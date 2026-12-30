# Visual QA review of the T-195 environment pass — 2026-12-30

First image-based review of the `-lfvisualqa` capture set (the previous rounds only recorded
pixel statistics; no one had looked at the frames).

**Two capture sets exist and they differ** (found while checking the timeline):

| Set | Files | Time | Framing | Content |
|---|---|---|---|---|
| A. Dist package run (`BUILD_AND_RUN.md` packaged command) | `Dist/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_*.png` (~430 KB each) | 14:43 | **letterboxed** (black bars) | pre-second-pass content: the pak is 14:36:34, before the 14:52 second env pass (512 px textures, pre-fork tree) |
| B. Dev exe cooked run (`-ResX=1280 -ResY=720` command) | `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/LFQA_*.png` (~1.6-1.9 MB each) | 14:39 | **full-frame 16:9** (not letterboxed) | cook is 14:38, after the 768 px textures + forked tree were on disk -> second env pass |

The first review pass below (sections A-C) was written from **set A** before that timeline was
understood. Section D is the re-review of **set B** (the current second-pass content). Where they
disagree, D wins; A's letterbox finding is a property of the packaged capture command, not of the
renderer.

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

## D. Re-review — set B, the current second env pass (cooked frames, 14:39, full-frame 1280×720)

Looked at all five cooked-dir frames (`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Screenshots/Windows/`).

**Confirmed improved in the second pass**
- `03` hero tree: forked trunk with stubby branch prongs under a clustered canopy, cast shadow
  connects cleanly to the trunk base — the "stamped mushroom" silhouette is gone on the hero tree.
- `01` spawn: the workbench is now a readable dark-leg table with tool/screen props on top (not a
  flat slab); the character is readable; sky gradient reads; shadows in this view are soft with
  good ambient fill.
- Trees/rocks in `03` no longer look ungrounded; the canopy tops only clip because the camera
  frames them that way.

**Still broken in the second pass (priority order)**
1. **The two vendor kiosks are still engine cubes plus a floating sign slab.** `01`: two tall
   untextured white cuboids flank the bench, and a small blue-white slab hovers at the top edge.
   `04`/`05`: from range the same pair reads as "two bright white squares floating side by side"
   above a grey block. Root cause identified: `LFVendorTerminal` looks for
   `/Game/Art/Meshes/SM_VendorTerminal`, which **does not exist** (`Art/Source/generate_assets.py`
   lists a `build_vendor_terminal` builder but `Art/Source/fbx/SM_VendorTerminal.fbx` was never
   exported and `Game/Content/Art/Meshes` has no such asset), so the constructor falls back to the
   Engine Cube body (120×120×260 cm) and keeps the visible `SignMesh` emissive cube at Z=290
   (160×20×50 cm) — the floating squares. (The concurrent session was mid-fix on this at review
   time: it has since added the kiosk builder and re-exported the FBX set.)
2. **No atmospheric perspective in the basin/range views** (`02`, `05`): hills stay as saturated
   and crisp as the midground and cut hard against a featureless sky; only `04` shows a little
   haze on the right-hand hills. Fog density/start distance is not doing visible work at basin
   scale.
3. **Terrain texture tiling and moiré** (`02`, `05`, also KI-043): the 768 px regolith repeats in
   visible grid bands on the far slopes, blurs up close; still one flat UV set with no macro
   variation or slope blend.
4. **Shadows inconsistent between views**: `01` looks soft/filled, `02` and `03` drop to
   near-black cores with hard edges and little bounce — likely exposure/auto-exposure differences
   between cameras rather than a shadow bug; worth pinning exposure for QA captures.
5. **Distant ferrite/crystal spires blow out to near-white** from bloom (`03`, `05`); the emissive
   is too strong for the exposure and facets disappear.
6. **Tree variety** is still one multi-lobe type repeated (`02`, `05`); scatter is uniform; tree
   scale next to the character in `01` still reads small.
7. **Framing**: hero canopy clipped at the top in `03`; bottom-edge props clipped in `05`.
8. Any HUD: still none (captures use `bShowUI=false`) — KI-044 stands for that part.

## E. Root-cause note for the capture letterbox (KI-044)

`BUILD_AND_RUN.md` documents two visual-QA commands:
- packaged: `Dist\Windows\LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -unattended -nosplash ...`
  (no `-ResX/-ResY`) -> the letterboxed set A frames;
- dev/cooked: `Game/Binaries/Win64/LivingFrontier.exe /Game/Maps/LandingBasin -lfvisualqa -windowed -ResX=1280 -ResY=720 ...`
  -> the full-frame set B frames.
So the letterbox comes from the packaged command not pinning the resolution/aspect. The packaged
command was updated to `-ResX=1280 -ResY=720` in the same change as this note; the HUD-less
capture (`bShowUI=false` in `ALFVisualCapture`) remains a separate open gap.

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
