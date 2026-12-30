# All-panel visual verification + HUD/panel fixes (T-217) — 2026-12-30

## Why

The T-212 fix (`NativeConstruct` -> `NativeOnInitialized`) made the 12 all-C++ UMG widgets render
for the first time, but only the HUD (`06_spawn_hud`) and the inventory panel
(`07_inventory_panel`) had been captured. The other ten widgets (map, crafting, social, character
sheet, settlement, mission, settings, trade, chat, main menu) had been built blind.

## Changes

### Visual capture (`LFVisualCapture.h/.cpp`)
- New `ELFCapturePanel` enum; `FShot.Panel` now selects one of the 12 panels. `ApplyPanel` closes
  all 12 panels through `ALFPlayerController::Close*` and opens the shot's one via `Open*`.
- Ten new shots on the same spawn vantage: `08_map`, `09_crafting`, `10_social`,
  `11_character_sheet`, `12_settlement`, `13_mission`, `14_settings`, `15_trade`, `16_chat`,
  `17_main_menu` (17 shots total). `-lfvisualqa` now proves every panel's widget tree reaches Slate.

### Fixes from the frame review
- **HUD legend clipped**: the single ~215-char legend was cut at the right edge after `M map |` at
  1280x720. Split into two lines (movement/actions; panel keys). Both lines fully visible.
- **HUD contrast**: `MakeLabel` now gives every HUD label a 1px dark glyph outline
  (`FSlateFontInfo::OutlineSettings`, black 0.85). A translucent `UBorder` behind the column was
  tried first and reverted: the column auto-sizes to its longest line, so the backing became a
  screen-sized dark rectangle covering ~60% of the frame (measured on the 19:38 capture).
- **Mission panel stray `|`**: contracts without a numeric progress field (Beacon of Hope, The
  Whole Basin) printed `     |   reward: ...`. The line is now built conditionally; those two read
  `     reward: +120 credits, +250 XP` / `+150 credits, +300 XP`.
- **Chat hint**: the ~185-char help line wrapped under the panel edge. Shortened to
  `Enter send - Esc leave - /tell <name> <msg> - /help` (one fully visible line).
- **Crafting disabled buttons**: Slate disables via `ESlateDrawEffect::DisabledEffect` (50% fade),
  so the dark label became grey-on-grey (2.36:1 measured contrast). The two craft buttons now get a
  dark `Disabled` brush (`DrawAs=Box`, tint 0.03/0.04/0.05) and a white label while disabled:
  measured bg [48,56,63], text [141,146,150] -> **3.79:1** on the 20:02 frame; Close button stays
  dark-on-light (readable).

## Verified

- Build Both succeeded; exe **19:53:34** (`.git/build_LivingFrontierEditor.log`,
  `.git/build_LivingFrontier.log`).
- `-lfvisualqa` (dev exe, real renderer, 1280x720): `.git/lfqa_panels6.log` **17 shots** captured.
  Vision review of the 20:02 set:
  - `08_map` — SURVEY MAP, legend, `Charted: 0 of 9 sites | S/B/V/P counts`, `YOU` + `?` markers,
    `? Nearest uncharted signal - 32 m`.
  - `09_crafting` — WORKBENCH / CRAFTING, RECIPES, both craft buttons disabled/dark, Close button.
  - `10_social` — PLAYERS IN THIS WORLD, `SOCIAL`, `1 connected`, `Pilot-... - level 1 - you`.
  - `11_character_sheet` — CHARACTER SHEET: STATS (Pilot, Health, Stamina, Level, Credits,
    Structures built, Contracts completed 0/7, Sites charted 0/9), EQUIPMENT, CONSUMABLES, RESPAWN.
  - `12_settlement` — SETTLEMENTS & STRUCTURES: `Structures in view: 9`, owner counts, 9 rows.
  - `13_mission` — FRONTIER CONTRACTS: `Completed 0 of 7 contracts`, First Light [ACTIVE], six
    [LOCKED]; Beacon of Hope / The Whole Basin now without the stray `|`.
  - `14_settings` — SETTINGS: controls, PANEL SHORTCUTS (7 rebind buttons + reset), GRAPHICS
    QUALITY (Low/Medium/High; current Low), ACCESSIBILITY (HUD size), LOOK SENSITIVITY, SOUND
    VOLUME, Close, Quit to desktop.
  - `15_trade` — TRADE: credits give/request fields, Offer/Accept/Cancel/Close, `No offer yet.`
  - `16_chat` — archived transcript, input box, one-line hint.
  - `17_main_menu` — THE LIVING FRONTIER, sign-in fields + `Sign in or create account`,
    `Host world (listen server)`, `Join local server (127.0.0.1:7777)`, `Continue offline
    (single player)`, `Quit to desktop`.
  - `06_spawn_hud` — no backing rectangle, outlined HUD text readable over bright ground, both
    legend lines complete.
- Unreal automation on exe 19:53:34: **13/13 Success, 0 failed** (`.git/automation_exe1953.log`).
- Peer T-216 2-client harness on exe 19:16:48 (contains the HUD/mission/chat/capture changes but
  not the final crafting-button pass): **27/27 gates PASS** (`.git/harness_r134.md`).

## Not asserted / still open

- Button clicks were not exercised from the frames (panel probes in the harness already open/close
  each panel; the visual frames only prove rendering).
- Panels are opaque and centred, so they cover the left HUD column where they intersect it.
- `loaded seq 1` persistence status still shows on the HUD (kept: it is the "server-backed
  session" indicator).
- Map field is an empty dark plan with text markers (no grid/terrain); trade numeric fields show
  `0` in low-contrast text; main-menu input placeholders are low contrast.
- Social panel still says `Friends, parties and guilds are not implemented yet.` although the
  guild backend exists (no guild UI yet).
- The 19:59 package (`Dist\Windows`, exe 19:53:34, built by the concurrent T-216 work) contains
  these changes but was not verified for them here.
