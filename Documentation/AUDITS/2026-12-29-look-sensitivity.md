# 2026-12-29 - Mouse-look sensitivity setting (client-side accessibility)

## Why

Phase 15 asks for adjustable sensitivity alongside the existing HUD scale / quality preset.
Mouse look was a hard-coded `2.2` multiplier in `TurnAtRate` / `LookUpAtRate`; the settings panel
offered graphics quality and HUD size only. This adds a persisted look-speed preset so a player
can slow down or speed up camera look on their own client.

## What changed

**New `Game/Source/LFGameplay/Public/LFClientSettings.h` + `Private/LFClientSettings.cpp`**
(`FLFClientSettings`, plain static helpers, no reflection):

- Constants: `MinLookSensitivity = 0.25`, `MaxLookSensitivity = 2.5`,
  `DefaultLookSensitivity = 1.0`, presets `SlowLookSensitivity = 0.5`,
  `FastLookSensitivity = 1.75`, `BaseLookMultiplier = 2.2`.
- `ClampLookSensitivity` (clamps, NaN -> default), `GetLookMultiplierFor` (base 2.2 x clamped
  sensitivity), `DescribeLookSensitivity` ("1.00x (default)", "0.50x (slow)", "1.75x (fast)",
  or a bare "1.20x" for other values), `GetLookSensitivity` / `SetLookSensitivity` (store
  `[LFAccessibility] LookSensitivity` in `GGameUserSettingsIni`, the same section the HUD scale
  uses; `Set` clamps and flushes).

**`LivingFrontierCharacter.cpp`**: `TurnAtRate` / `LookUpAtRate` now multiply the axis value by
`FLFClientSettings::GetLookMultiplierFor(FLFClientSettings::GetLookSensitivity())` instead of a
hard-coded `2.2f`. This is client presentation only and non-replicated - server-authoritative
gameplay is unchanged.

**`LFSettingsWidget`** (panel opened with Escape): new **LOOK SENSITIVITY** section showing
`Current look speed: 1.00x (default)` and three buttons `Look speed: Slow (0.5x)`,
`Look speed: Normal (1.0x)`, `Look speed: Fast (1.75x)`. The label refreshes when the panel
re-opens (`SetPanelOpen`) and after a click. Presets take effect immediately for the local pawn.

**New `Private/LFClientSettingsTest.cpp`**: Unreal Automation test
`LivingFrontier.Client.LookSensitivity` - clamping (low/high/default/NaN), the effective
multiplier for default/slow/fast/overflowing sensitivity, labels, and a save/read round trip
through `GGameUserSettingsIni` that restores the original saved value afterwards.

## Verification (executed 2026-12-29)

1. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 131.93 s,
   Game `Result: Succeeded` 63.41 s (exe 01:37:45).
2. **Automation** (`UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"`,
   `.git/automation_r106.log`): `Found 6 automation tests` -> **6 Success / 0 Fail**:
   `LivingFrontier.Client.LookSensitivity` (new), the two `LivingFrontier.Chat.*` tests and the
   three `LivingFrontier.Networking.*` tests.
3. **2-client 100 s harness** on the same exe:
   - first run (`.git/harness_r106.md`): 19 PASS / 7 FAIL - the in-game trade check failed and
     the six chained probes (trade wire/accept/cancel, chat wire, chat validation, sprint) never
     ran. This is the known intermittent trade-check failure (KI-035): partner
     `char_Krishna-C060D6AC4B13` in-memory credits 5 but stored 1, with `Save ... refused
     (economy_conflict) - reloading` in the server log. Settings panel, HUD scale and all other
     gates passed.
   - second run (`.git/harness_r106b.md`): **26 PASS / 0 FAIL**, including the trade check and all
     chained probes. So the first failure was the intermittent KI-035, not this change.

## Limits / notes

- Sensitivity is **client-local and per install** (GameUserSettings.ini), a single multiplier for
  both yaw and pitch; there is no separate horizontal/vertical or ADS sensitivity, no gamepad
  look, no numeric entry/slider (three presets only). It applies to the local pawn's
  `TurnAtRate`/`LookUpAtRate` - not to the camera boom or to any server state.
- No UI automation or harness gate asserts the look preset was applied (the automation test
  covers clamping/multiplier/labels/persistence only; the settings panel open/close gate still
  passes, as does HUD scale). A probe that clicks the new buttons was not added to
  LFAutoTestReporter (not edited this round).
- The labels show the saved multiplier even before a player clicks; default is 1.0 when no
  config value exists. `DescribeLookSensitivity` appends tags only for exact preset values.
- First harness run's trade failure is the pre-existing KI-035 intermittent; it is not claimed
  fixed here (the other agent's T-107 note records its own 26/26 after reverting a probe
  experiment).
