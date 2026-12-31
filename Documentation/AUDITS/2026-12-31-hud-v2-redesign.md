# HUD v2 redesign (T-246) — 2026-12-31

The T-245 image review of `LFQA_06_spawn_hud.png` called the HUD "a wall of text": eleven
same-weight lines (stats, compass, 8-step objectives checklist, contract, debug `loaded seq` text
and a 2-line full control legend) drawn directly over bright terrain and sky with no backing, no
bars, no hierarchy and a control legend that clipped at 1280x720. This task rebuilds the HUD
layout in place (all-C++ UMG, `ULFGameHUDWidget`).

## What changed

**Layout.** A left column of three dark translucent panels with one shared width (380 UMG
logical px, `SizeBox`-forced so the right edges line up) plus a shortcut pill:

| Panel | Content |
|---|---|
| VITALS | `LV n  |  XP x / y` + `CREDITS n` header row, XP bar, `HEALTH n / n` + health bar, `STAMINA n / n` + stamina bar, `Ferrite n | Medkit n [H]` (the `[H]` hint only when a medkit is carried), scanner state (`Scanner: not crafted (Workbench)` / `Scanner ONLINE - [F] survey`) |
| NAV | `HEADING NE 035`, up to two nearest bearings one per line (`uncharted signal NE 32 m`, `respawn beacon`, `outpost`, `supply kiosk`), `SITES x / n charted` with `(all charted)` |
| OBJECTIVES | `OBJECTIVES done / total`, the next two incomplete steps (`- ...`), `(+N more)`, then a blank line and `CONTRACT  <title>  [L]` (or `CONTRACTS all complete`) |
| hint | `[F1] Controls  |  [Esc] Settings  |  [Enter] Chat` in its own dark pill |

**Bars.** Custom track+fill bars (`UBorder` inside a fixed `USizeBox`/`UCanvasPanel`, width set
fractionally each tick by `SetBarFill`) instead of engine text-only readouts; health bar/readout
flashes red on damage as before, fill heights 12 / 8 / 5 px.

**F1 controls overlay.** New `ULFGameHUDWidget::ToggleControlsHelp()` + `ALFPlayerController::
ToggleHudHelp()` / `IsHudHelpOpen()`; F1 is bound in `SetupInputComponent` via `BindKey(EKeys::F1)`
(not part of the rebindable panel-shortcut table). The overlay is a centred 800x540 dark panel
whose 22 body lines are hard-wrapped by hand at <= 58 characters (UMG font-14 glyphs measure
~12.3 logical px, so the 750 px wrap fits ~61 characters). The old two-line legend is gone.

**World event banner.** Now a centred dark pill at the top (`BORDER`, 600x34 logical): amber while
Aether Bloom / Salvage Rush runs, dim grey for `NEXT WORLD EVENT in N s`.

**`loaded seq` line.** `PersistText` is now hidden for a normal player session while persistence is
`Ready`; it is shown when the state is not Ready (offline / loading / failed) and always under
`-lfautotest` (reporter present), where the sequence number is QA evidence.

**HUD-scale-aware anchoring.** `UpdateAnchoredLayout()` positions the prompt, banner, toast, help
overlay and survey archive in *logical* pixels (`screen / HudScale`) because the whole widget is
render-scaled around its top-left corner; previously a 1.3x HUD pushed the bottom-anchored prompt
off screen. (At 1280x720 UMG's DPI scale is 0.667, so the widget lays out on a 1920x1080 logical
canvas; sizes above are logical px.)

**Probes / capture.**
- `LFAutoTestReporter` HUD-help probe (34-36 s): simulated F1 tap through
  `InputKey -> BindKey(EKeys::F1) -> ToggleHudHelp`, open then closed assertion.
- `multiplayer_harness.ps1` gate **`HUD controls overlay (F1)`** (30 gates now).
- `LFVisualCapture` shot **20_controls_overlay** (F1 overlay open over the new HUD, 20 shots now);
  `ELFCapturePanel::ControlsHelp`, closed between shots like the panels.

**Build fix (shared tree).** `LFGuildWidget.cpp` and `LFMarketWidget.cpp` both define the same
anonymous-namespace JSON helpers (`ParseRootObject`, `StringField`, `IntField`, `BoolField`,
`SerializeJsonObject`). After a source change UBT re-batched them into one unity blob and the build
failed with C2084 duplicate bodies. The `LFGuildWidget.cpp` helpers are renamed with a `Guild`
prefix (mechanical rename, no behaviour change).

## Verification

- **Build Both OK** — `LivingFrontierEditor` and `LivingFrontier` Win64 Development, exe 13:55:10.
- **Unreal automation 15/15 Success**, exit 0 (`.git/automation_hud2.log`).
- **Visual QA** `-lfvisualqa` 20 shots 1280x720 exit 0 (`.git/lfqa_hud7.log`), reviewed with vision
  analysis: `LFQA_06_spawn_hud.png` — three panels with a shared right edge, no clipped text,
  transcription matches the design; `LFQA_20_controls_overlay.png` — centred panel, all 22 lines
  intact inside the box, nothing wrapped or clipped; `LFQA_08_map.png` — map panel unchanged.
- **2-client 100 s harness: 30/30 gates PASS** (`.git/harness_hud1.md`), including the new
  `HUD controls overlay (F1)` gate and the existing `HUD scale accessibility` gate; authority
  18 passed / 0 failed; 0 fatal/ensure.

## Defects found and fixed during the cycle

1. **C4458** — local `Slot` variables in the new helpers hide `UUserWidget::Slot`; renamed.
2. **Unity collision** (above) — `LFGuildWidget.cpp` helper rename.
3. **Canvas slot offsets.** First pass passed far-edge coordinates `(X,Y,X+W,Y+H)`; in
   `SConstraintCanvas` a non-stretched slot treats `Offset.Right/Bottom` as the widget *size*
   (`Size = FVector2D(Offset.Right, Offset.Bottom)`), so the help overlay came out 1350 logical px
   wide pinned to the bottom-right corner (captured and measured in `LFQA_20`). Reverted to
   `(X, Y, W, H)`; re-measured: banner 400 px wide centred, help panel 520x347 px centred.
4. **Wrapping.** First capture: 280 px panels wrapped font-16 lines every ~22 characters
   ("Craft the Survey Scanner" took four lines). Widened the column to 380 and dropped body
   fonts to 14-16; then hand-wrapped the help overlay after two more capture rounds where the
   wrap point landed mid-key (`K` / `character`, `G` / `guilds`) and the content overflowed the
   470 px / 520 px panel heights. Final: 800x540 slot, 22 lines, 1.0-1.5 lines bottom padding.

## Limits / residual issues (KI-049)

- The HUD is still text-first: no icons, no minimap, no compass strip, no world-space markers;
  the prompt is still text-only.
- F1 is a fixed key (deliberately not in the rebindable shortcut table); the help overlay text is
  hard-coded English (the whole project is not yet localised — same as every other panel).
- The 1.3x HUD scale is verified by the probe (render scale applied/restored) and by the
  anchored-layout arithmetic, not by a 1.3x screenshot.
- A centred panel opened over the HUD (e.g. map, help) still overlaps the right edge of the left
  column by ~20 px at 1280x720 (pre-existing; recorded in the T-217 audit).
- `Dist\Windows` (exe 02:22:39) predates this change; it needs a repackage.
- No human interactive play pass; screenshots were reviewed by image analysis only.
