# Centre reticle + floating target marker (T-247) — 2026-12-31

Follow-up to the T-246 HUD review, which listed as its "missing interaction feedback" defect
that the bottom prompt named the verb but nothing on screen marked *which* object the prompt
referred to, and that there was no aim reference at all. This adds two small HUD elements to
`ULFGameHUDWidget`:

- **Centre reticle** — an 8x8 dark backing square (`ReticleBack`, 0.55 alpha) with a 4x4 dot
  (`ReticleDot`) on top, positioned by `UpdateAnchoredLayout()` at the centre of the visible
  logical canvas `(LW-4)/2, (LH-4)/2`. The dot is white at 0.9 alpha normally and turns amber
  `(1.0, 0.82, 0.3)` the moment a target is traced (same `Prompt`/`Label` state that drives the
  bottom prompt).
- **Target marker** — a dark translucent pill (`TargetMarkerPanel`, 0.72 alpha, padding 8x2) with
  amber 16 pt text (`TargetMarkerText`) that floats above the traced object's origin (+110 cm) and
  names it: `Ferrite Node`, `Workbench`, the structure type name (`Habitat` / `Aether Beacon`),
  `Supply Terminal` or `Ferrite Cache Kiosk`, or the discovery site's display name when the Survey
  Scanner trace wins. Shown only when `TraceInteractTarget()` / `TraceScannableTarget()` returns
  a labelled target and `ProjectWorldLocationToScreen()` succeeds (fails behind the camera);
  collapsed otherwise.

**Projection maths.** `ProjectWorldLocationToScreen` returns viewport (physical) pixels, while the
HUD widget lays out in slate units (1920x1080 at a 1280x720 viewport, DPI factor 0.667) and is
render-scaled by `AppliedHudScale` around its top-left corner. The marker slot is placed with
anchors (0,0), alignment (0.5, 1), auto-size on, offsets `(px / ((ViewportX / LocalX) * HudScale), py / (...), 0, 0)`,
so the pill is centred on the target horizontally and sits just above it, at any resolution and
HUD scale.

## Verification

- **Build Both OK**, exe 14:39:37.
- **`-lfvisualqa` 20 shots exit 0** (`.git/lfqa_hud9.log`). `LFQA_06_spawn_hud.png`: pixel probe at
  the screen centre shows the reticle rendering — a bright 2x2 centre patch (luma 239) inside a
  dark ~6x5 patch (luma 90-101) at x 637-642, y 357-362, i.e. the 4x4 dot on its 8x8 backing at
  logical (958, 538) scaled to 1280x720. The first capture with a bare 0.6-alpha white dot
  measured only +10 luma over the bright ground (not visible in play); the dark backing and 0.9
  alpha fixed it.
- **Unreal automation 15/15 Success**, exit 0 (`.git/automation_hud3.log`).
- **2-client 100 s harness 30/30 gates PASS** (`.git/harness_hud2.md`), authority 18 passed /
  0 failed; the client `Interact()` probe shots mean client HUD ticks ran the trace + marker code
  path without an ensure or crash.

## Limits

- The floating target marker has **not** been captured in a rendered frame: no visual-QA vantage
  has the player pawn within interact range of a target (the capture camera is not the pawn's own
  aim), so only the reticle is screenshot-verified; the marker's projection path is exercised only
  by the harness clients' HUD ticks.
- In third person the reticle dot sits over the avatar at screen centre (standard for an
  over-shoulder camera but worth a human look).
- No human play/feel pass (unchanged from T-246).
- `Dist\Windows` (exe 02:22:39) still predates T-246/T-247; repackage owed.

## Addendum — exe 15:05:33 (T-248: settings controls list synced; marker observed in LFQA_14)

- **Settings CONTROLS list synced with the HUD (T-248).** `LFSettingsWidget.cpp` still carried the
  pre-T-246 three-line controls legend (no crouch, no Shift+B, no guilds/market/social/sheet/
  settlements/contracts, no F1). Replaced with five lines in single-space pipe format, each
  <= 69 characters so the auto-sized (non-wrapping) settings panel keeps its width:
  `WASD move | Mouse look | Shift sprint | Ctrl crouch | Space jump`,
  `E interact | F scan | H medkit | B build | Shift+B Beacon | X demolish`,
  `I inventory | M map | C crafting | O players | G guilds | K character`,
  `N settlements | L contracts | J archive | T trade | P exchange`,
  `Enter chat | Esc settings | F1 controls overlay`.
- **Verified on exe 15:05:33:** Build Both OK; `-lfvisualqa` 20 shots exit 0 (`.git/lfqa_hud10.log`)
  — `LFQA_14_settings.png` transcribes all five lines and the SETTINGS panel is fully inside the
  frame (not clipped top/bottom); Unreal automation 15/15 Success (`.git/automation_hud4.log`);
  2-client 100 s harness **30/30 gates PASS** (`.git/harness_hud3.md`), authority 18 passed /
  0 failed. `LFQA_06_spawn_hud.png` reticle pixels confirmed again in this run (bright 2x2 centre
  luma 239 inside a dark ~6x5 patch luma 87-101 at x 637-642, y 357-362).
- **Marker seen in a rendered frame.** `LFQA_14_settings.png` shows the T-247 target-marker pill
  reading `Habitat` at the projected position of a habitat structure along the capture camera's
  aim — dimmed behind the translucent settings panel (HUD z-order 10, panels above), which also
  shows the marker can sit near the top-centre world-event banner when the traced object is far
  away and high on screen. First rendered evidence of the marker; a clean unobstructed marker
  frame is still owed.
- The settings panel's "PANEL SHORTCUTS" summary still uses its own names (O social, K sheet,
  L missions) while the controls list says O players / K character / L contracts - same panel,
  two vocabularies (cosmetic, noted by the image review; not changed here).
