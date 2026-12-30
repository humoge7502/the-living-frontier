# Dark input-field style for every text input — T-225, 2026-12-30

## Problem

Every text input in the game used the engine's default `UEditableTextBox` style: a light grey
brush with a pale placeholder. On the dark panels this read as near-unreadable (flagged in the
T-215, T-220 and T-223 visual reviews: "pale grey on white", "low contrast placeholder"). There
were nine inputs in five widgets: main-menu email / password / new-pilot name, chat input, trade
give / request credits, the three guild inputs and the five market inputs.

## Fix

New `Game/Source/LFGameplay/Public/LFWidgetStyle.h` with an inline helper
`LFApplyDarkInputStyle(UEditableTextBox*)`: takes the widget's `FEditableTextBoxStyle`, tints
the four background brushes dark (normal 0.05/0.07/0.09, hovered 0.07/0.10/0.13, focused
0.09/0.13/0.17, read-only 0.04/0.05/0.07, alpha 0.96), sets `ForegroundColor` /
`FocusedForegroundColor` pale (0.92/0.95/0.98) and `ReadOnlyForegroundColor` mid grey, then
applies `SetWidgetStyle` + `SetForegroundColor`.

Applied at construction in all five widgets:

- `LFMainMenuWidget.cpp` — `EmailBox`, `PasswordBox`, `NewPilotBox`
- `LFChatWidget.cpp` — `InputBox`
- `LFTradeWidget.cpp` — `GiveBox`, `RequestBox`
- `LFGuildWidget.cpp` — the `AddInput` helper (3 inputs)
- `LFMarketWidget.cpp` — the `AddInput` helper (5 inputs)

No layout or behaviour changed.

## Verified (exe 23:01:23)

- Build Both OK.
- **Unreal automation 15/15 Success** (`.git/automation_inputstyle.log`).
- **`-lfvisualqa` 19 shots** (`.git/lfqa_inputstyle.log`, 23:06). Vision review:
  - `LFQA_17_main_menu.png`: email and password fields are dark charcoal rectangles with light
    grey placeholders, "readable but muted".
  - `LFQA_18_guild_panel.png`: the three inputs are dark fields with light placeholders, "not
    light-grey with pale text".
  - `LFQA_19_market_panel.png` from the same run (same helper) — inputs dark.

## Not asserted / open

- Only placeholders were visible in the frames; typed text, hover and focus colours were not
  captured separately.
- The placeholder is still dimmer than body text by design (Slate draws hint text faded).
- The panel-over-HUD overlap and the raw seller GUID in market rows remain as noted in T-220 /
  T-223.
