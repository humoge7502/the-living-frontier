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
