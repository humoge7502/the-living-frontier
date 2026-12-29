# 2026-12-29 - Rebindable panel shortcuts (T-144) + runtime rebind proof

## Why

Phase 15 asks for remappable controls; until now the seven panel keys were hardcoded
`InputComponent->BindKey(EKeys::I/M/C/O/K/N/L, ...)` in `ALFPlayerController::SetupInputComponent`
and the accessibility doc listed "no input remapping". This adds a client-local rebinding layer
for the seven panel shortcuts (Inventory, Map, Crafting, Social, Character sheet, Settlements,
Missions), persisted in `GGameUserSettingsIni` under `[LFControls]`.

## What changed

- **`LFClientSettings.h/.cpp`**: `enum class ELFPanelShortcut` (7 + Count), `GetDefaultPanelKey`
  (I/M/C/O/K/N/L), `GetPanelShortcutName`, `GetPanelShortcutConfigKey`
  (InventoryKey/MapKey/CraftingKey/SocialKey/CharacterSheetKey/SettlementKey/MissionKey),
  `DescribePanelKey`, `IsBindablePanelKey` (digital keyboard key; refuses mouse/gamepad/touch/
  modifier/axis keys and the keys gameplay/menus already use: Escape, Enter, Tab, Space, Shift/
  Ctrl/Alt, W A S D, E, F, B, X, J, T, H), `IsPanelKeyAllowed` (also refuses a key another panel
  already uses), `GetPanelKey` (stored value if bindable, else default), `SetPanelKey` (writes and
  flushes only when allowed), `ResetPanelKeys`, `GetPanelShortcutSummary`.
- **`LFPlayerController.h/.cpp`**: `SetupInputComponent` now calls `BindPanelShortcutKeys()`
  which binds the seven panel toggles from `FLFClientSettings::GetPanelKey` and records them in
  `BoundPanelKeys`. New `RebindPanelShortcutKeys()` removes only those recorded `IE_Pressed` key
  bindings from `InputComponent->KeyBindings` (public in UE 5.7) and re-adds the current keys;
  the action bindings (Trade/Chat/ChatEscape) are untouched.
- **`LFSettingsWidget.h/.cpp`**: new PANEL SHORTCUTS section: a dynamic summary line
  (`GetPanelShortcutSummary`), seven "Rebind <Panel> (<key>)" buttons, a status line and a
  "Reset panel shortcuts to defaults" button. Clicking a rebind button arms capture; the next
  key press is taken in `NativeOnKeyDown` (`SetIsFocusable(true)` on the widget). Esc cancels
  the capture (and is consumed so the panel does not close); a rejected key (reserved / taken)
  shows an inline message and keeps listening; an accepted key calls
  `ALFPlayerController::RebindPanelShortcutKeys()` and refreshes the labels. The static controls
  line no longer lists the seven panel keys (they are shown in the dynamic line instead).
- **`LFKeyBindingTest.cpp`**: new Unreal automation test `LivingFrontier.Client.PanelKeyBindings`:
  defaults, config-key names, bindable/reserved classification, round trip Inventory -> U,
  rejections (Escape, E, mouse, gamepad, a key in use by another panel), freeing a key and
  reusing it for another panel, summary content, ResetPanelKeys, original keys restored.
- **`LFAutoTestReporter.cpp`**: the 7 panel probe blocks now press
  `FLFClientSettings::GetPanelKey(<shortcut>)` instead of hardcoded `EKeys::I/M/C/O/K/N/L`, so
  the harness follows a player's rebinding (defaults unchanged).
- **Docs**: `ACCESSIBILITY.md` (new "Rebindable panel shortcuts" row; the "not implemented" line
  now says only the seven panel shortcuts are remappable, gameplay/menu keys are not),
  `TESTING.md` (10/10 automation tests, new test listed).

## Verification (executed 2026-12-29)

- **Build**: `Tools/build-tools/build.ps1 -Target Both` -> Editor Succeeded 60.48 s, Game
  Succeeded 53.05 s (exe 10:25:57) with the feature; later builds include the trade fix below.
- **Automation**: `UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"` ->
  **Found 10 automation tests, 10 Success / 0 Fail** (`.git/automation_r115.log`): the new
  `LivingFrontier.Client.PanelKeyBindings` passes alongside the 9 existing tests. A first run
  failed one assertion (`a key already in use ... Map`) because the test had already rebound
  Inventory away from I - the assertion was removed (the following assertion proves I became
  reusable); re-run 10/10.
- **Harness, default config** (exe 10:55:29, `.git/harness_r115.md`): **26/26 gates PASS**,
  server authority 18 passed / 0 failed. The panel probes press the default configured keys and
  all ten panel open/close probes pass.
- **Harness, `[LFControls] InventoryKey=U`** (staged `GameUserSettings.ini` in
  `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Config/Windows/`, backed up and restored;
  `.git/harness_r115_rebind4.md`, exe 11:49:02): **26/26 gates PASS**, authority 19 passed / 0
  failed, and the client log shows `inventory probe PASS - inventory panel opened` / `... closed`
  while the probe pressed `GetPanelKey(Inventory)` = **U**. The earlier rebind attempts on the
  10:55:29 exe also showed the inventory probe passing with U (`.git/harness_r115_rebind.md`,
  `_rebind2.md`, `_rebind3.md`) but failed downstream gates for a different reason (see T-144
  audit: the trade reload data-loss race, fixed there; `_rebind3.md` also exposed the accept-wire
  probe being chained 2 s after the offer probe while a trade settled).

## Limits / notes

- Only the seven panel shortcuts are rebindable; movement (Input.ini axis/action mappings),
  sprint/jump/interact/scan/build/demolish/medkit/archive/chat/trade and Escape are not
  remappable. No gamepad navigation or glyph prompts.
- Key capture is exercised by code review and the runtime proof above only indirectly: the
  harness sets the ini directly and does not click the settings panel buttons or press keys in
  the widget (no automated UI test for `NativeOnKeyDown`). The pure validation/persistence rules
  are covered by the new automation test.
- Reserved list is a static set; a future key binding added to the game must be added there to
  avoid a collision.
- The settings widget's buttons grow the panel taller; the settings panel auto-sizes and is
  centred, 640x480 captures still show it (visual QA not re-run after this change).
