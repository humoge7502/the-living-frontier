# Cycle 12 — workbench & vendor terminal restyle, cycle-11 perf re-measure

Date: 2027-01-02
Branch: `feat/phase0-foundation`
Gallery: `Documentation/VISUAL_OVERHAUL/gallery/30_workbench_terminal_restyle_20270102/` (20 LFQA JPG previews via LFS)
Baseline: `29_spire_basalt_instanced_foliage_20270102/` (cycle 11)

## 1. What changed

Closes the remaining "office kiosk / desk" prop defect from the 2027-01-01 vision review:

| Prop | Before | After |
|---|---|---|
| `SM_Workbench` | flat slab on 4 plain legs + backboard (≈36 tris) | 628 tris: field-bench top with splayed square-tapered A-frame stabilisers on round rocker foot pads, diagonal gusset braces, slanted rear instrument mast, overhead tool rail with 3 hanging tool silhouettes, angled holographic console arm, 3 sample canisters with caps, front amber status strip and drawer handles |
| `SM_VendorTerminal` | plain box plinth + pedestal + tilted screen (≈30 tris) | 300 tris: chamfered weighted base with bolt lugs, ribbed 3-collar pedestal column, slanted screen bay with hood visor, side conduit tubes arcing into the bay, cantilevered lower interaction shelf, amber scanner strip and hood bar |

Files: `Art/Source/generate_assets.py` (`build_workbench`, `build_vendor_terminal`), re-exported FBX (`Art/Source/fbx/SM_Workbench.fbx`, `SM_VendorTerminal.fbx`), reimported `/Game/Art/Meshes/SM_Workbench.uasset` (92,828 bytes) and `SM_VendorTerminal.uasset` (89,860 bytes).

Material slots are unchanged (2 for workbench: body + trim; 3 for vendor: body + screen + trim), so `apply_mesh_material_overrides()` wiring in `make_landing_basin.py` is untouched and valid.

## 2. Verification

| Check | Result |
|---|---|
| Blender export | `32 assets written`, exit 0; `SM_Workbench: 628 tris`, `SM_VendorTerminal: 300 tris` |
| Mesh reimport | both `Interchange import completed` + `Saving Package` (exit 3 is the known cosmetic post-save Slate assert) |
| Map rebuild | `link() stats: ok=691 optional_fallbacks=0 failed=0`, `LF_LEVEL_OK saved=True`, 0 errors / 12 warnings |
| Cook | 635/642 packages, 0 errors, 0 warnings (incremental, 11 s) |
| LFQA capture | 20/20 (`LFQA_*.png`) |
| LF_PERF | **8.85 ms avg / 113.0 FPS**, p50 8.37, p95 10.26, max 244.42, 409 draws, 850,171 prims, 303.9 MB texMem — cycle 11 perf for the per-instance foliage change is now measured and within the historical 8.42–8.95 ms spread |
| Palette (LFQA_01 spawn) | luma 115.7 / sh 2.3 % / br 6.3 % / sat 0.20 / warm +2.9 (cycle 10: 115.8 / 2.4 / 6.4 / 0.21 / +2.7) — stable |

## 3. Still open (tracked, not claimed complete)

- Ground micro-detail pebble/grain layer on `M_Terrain` — not added this cycle (existing detail normal + micro normal remain).
- No human/vision re-review of cycle 11–12 frames yet.
- The 2026-12-31 acceptance checklist still lists "deep water" (shallow reflective pond only) and procedural-only creature/explorer animation (no skeletal rig) as partial items.
