# UMG render fix (all 12 widgets were invisible) + HUD capture + kiosk/crystal/haze pass (T-212) — 2026-12-30

## The bug: every all-C++ UMG widget rendered an empty spacer

Every `ULF*Widget` class built its widget tree inside `NativeConstruct()`:

```cpp
void ULFGameHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(...);
    WidgetTree->RootWidget = Root;
    ...
}
```

In UE 5.7 `UUserWidget::RebuildWidget()` (`Engine/Source/Runtime/UMG/Private/UserWidget.cpp:1179`)
creates the Slate content from `WidgetTree->RootWidget` **before** `OnWidgetRebuilt()` calls
`NativeConstruct()` (same file, line 1223):

```cpp
TSharedRef<SWidget> UserRootWidget = WidgetTree->RootWidget
    ? WidgetTree->RootWidget->TakeWidget()
    : TSharedRef<SWidget>(SNew(SSpacer));   // <- null root at this point
...
void UUserWidget::OnWidgetRebuilt() { ... NativePreConstruct(); NativeConstruct(); }
```

So `RebuildWidget()` saw a null root, returned an empty `SSpacer`, and the tree built a moment
later in `NativeConstruct()` was never handed to Slate. **All 12 UMG widgets — HUD, main menu,
inventory, map, chat, crafting, social, character sheet, settlement, mission, trade, settings —
were invisible in every build**, while their `UUserWidget` object still existed and ticked
(`LF HUD: first tick with character ...` kept logging, open/close probes checked booleans and
scale getters). That is why 20+ UI tasks passed "tests" without a single UI pixel ever being
seen: ticking/API state is not rendering.

### Fix
Rename the 12 widgets' `NativeConstruct()` override to `NativeOnInitialized()` (`.h` + `.cpp`,
24 files). `UUserWidget::Initialize()` calls `NativeOnInitialized()` (UserWidget.cpp:175)
during `CreateWidget`, i.e. **before** `TakeWidget()`/`RebuildWidget()`, so the tree exists when
Slate content is built. No other logic changed; a pure mechanical rename including the
`Super::` call.

### Evidence
- exe **16:44:24** (Editor 61.96 s + Game 33.66 s, build Both OK).
- Dev-exe `-lfvisualqa` (`.git/lfqa_env10.log`, 6 shots, 1280×720 full frame, real D3D12):
  `LFQA_06_spawn_hud.png` now shows the full HUD — transcribed top-to-bottom:
  `Ferrite Shard: 0 | Field Medkit: 0 (H use)` · `Health: 100 / 100` · `Stamina: 100 / 100` ·
  `Level 1 (100 XP to go)` · `Credits: 0` · `NEXT WORLD EVENT in 17 s` ·
  `Survey Scanner: not crafted — Workbench needs 3x Ferrite` · `Sites charted: 0 / 9` ·
  `Heading NE 035 | uncharted signal NE 32m | supply kiosk NE 5m` · `OBJECTIVES` checklist
  (7 rows) · `Next contract: First Light - Survey 1 discovery site` · `loaded seq 1` ·
  controls legend.
- Headless dev-exe `.git/art_ground_test4.log`: 0 pawn recoveries, authority **19/0**,
  demolish **3/0**.
- 2-client 100 s harness `.git/harness_art3.md`: **27/27 gates PASS** (`all checks passed`),
  authority 19/0 (peer T-211 separately ran a rendered 27/27 on the earlier 16:05:57 exe).
- **Panel render check (exe 17:08:54, `.git/lfqa_env11.log`)**: 7th capture `07_inventory_panel`
  opens the inventory via `ALFPlayerController::OpenInventory()` for one shot. Frame shows the
  HUD plus the dark `INVENTORY & FIELD RECORD` panel (`I closes this panel. Values are
  server-authoritative.`, Credits, Level/XP, Survey Scanner, structures, `RESOURCES`, `(no
  resources gathered yet)`). Same exe: `06_spawn_hud` 1.83 MB, `07` 1.82 MB, 7 shots total.
  HUD/panel legibility limits observed: no backing scrim on the HUD (text washes out over bright
  props), bottom controls line clips after `M map |` at 1280×720, inventory panel sits near the
  HUD objective column, `loaded seq 1` debug line remains in the HUD.

## KI-044: visual capture frames
- `ALFVisualCapture::BeginPlay` now forces a 16:9 **1280×720 windowed** frame via
  `UGameUserSettings` when unattended (the packaged/QA command ran at 640×480 and the scene
  rendered as a 640×360 strip between black bars).
- `FShot` gained `bShowUI`; shots 1-5 stay world-only (`false`), new shot 6 `06_spawn_hud`
  captures the same spawn vantage with `RequestScreenshot(name, bShowUI=true)`.

## KI-045 art items landed in the same build
- **Kiosks (a):** new `SM_VendorTerminal` mesh (96 tris: plinth, tapered pedestal, desk lip,
  tilted lit screen, amber trim strip, side vents) authored in `generate_assets.py`;
  `ALFVendorTerminal` uses it when present and hides the old emissive sign cube — the two
  untextured box kiosks and the "floating cyan squares" (their sign slabs) are gone.
- **Crystals (c):** `M_Crystal` emission cut from `(0.1, 1.6, 1.9)` to `(0.03, 0.42, 0.55)`
  (recreated each map build), FBX emissives reduced (ferrite crystal `2.0 → 0.55`, grazer glow
  `4.0 → 1.3`, predator eye `5.0 → 1.6`, explorer visor `2.5 → 1.2`, bench trim `1.5 → 1.0`),
  post-process bloom `0.45 → 0.22`. Shot 03/04 crystals now read as pale-cyan / violet faceted
  shards, not clipped white.
- **Aerial perspective (b):** fog density `0.024 → 0.030` — shot 04 now shows haze blending the
  distant hills into the sky.
- **Lighting (d):** sun `11.0 → 9.5`, skylight `0.8 → 1.05` (fill), exposure bias `0.35 → 0.12`.
- **Terrain tiling (KI-043 part):** `M_Terrain` samples `T_Regolith_BC` twice — detail at UV0 and
  a macro copy at 0.115× UV (~70 m per tile) — blended 45/55 before the vertex-colour tint.
- **Import pipeline:** `import_assets.py` now clears `/Game/Art/Meshes` and rebuilds the set.
  Root cause found the hard way: deleting only the generated `M_*` assets and re-importing with
  `replace_existing` left every existing mesh's material slots `None` (default grey trees, grey
  rocks) while a brand-new mesh (vendor) got its materials. After the clean rebuild all 21
  `M_*` material instances and 9 meshes exist (verified visually: teal canopies, cyan kiosk
  screens, violet crystals). Cook `.git/cook_art4.log` 498 packages.

## Honest limits / still open
- Only the **HUD and the inventory panel** are screenshot-verified (`06_spawn_hud`, `07_inventory_panel`).
  The other 10 widgets now have a real widget tree via the identical rename but have **not** each
  been captured in a frame yet (main menu, map, chat, trade, crafting, social, character sheet,
  settlement, mission, settings).
- Consequence: a normal (non-`-lfautotest`, non-`-lfvisualqa`) launch now actually shows the
  main menu that was previously invisible; that flow has not been visually verified end-to-end.
- HUD legibility: text sits directly over bright geometry with no backing panel/shadow; the
  bottom controls line clips past `M map |` at 1280×720 wide. HUD scale setting exists
  (`[LFAccessibility] HudScale`).
- Still open from KI-045: tree variety (one mesh, uniform scatter), shadow consistency between
  views, terrain aliasing/moiré; KI-011 (stylized prototype art) remains open; KI-043 improved
  but not closed.
- No real-renderer frame-time measurement of the new meshes/material; no audio change; the
  packaged `Dist/Windows` candidate (exe 13:59:24) predates this fix.
