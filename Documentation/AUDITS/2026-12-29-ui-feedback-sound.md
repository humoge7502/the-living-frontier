# 2026-12-29 - UI feedback sound: S_UI tick on panel open/close (T-163)

## Why

Phase 14 lists "UI feedback" and the audio register said there were no UI sounds. Opening or
closing the inventory, map, crafting, social, sheet, settlement, mission, trade or settings
panels was silent. This adds a short original synthesized UI tick played by the local player
controller whenever one of those panels opens or closes.

## What changed

- **`Art/Source/generate_audio.py`**: `ui_click()` - a short soft tick: a 1250 Hz decaying sine
  blip (~0.05 s) mixed with a tiny noise transient; written in `main()` as `S_UI.wav`.
- **`Art/Source/wav/S_UI.wav`** (4454 bytes, 44.1 kHz mono 16-bit, RIFF/WAVE verified): rendered
  in memory in a temp copy of the generator and base64-emitted on stdout (a Python child cannot
  write the repo here), written by PowerShell.
- **`Art/Source/import_audio.py`**: `S_UI` added to `ASSETS`. Headless import
  (`.git/import_audio_r122b.log`): `imported 12/12 asset(s): ... S_UI ...`; the other eleven
  `.uasset` files re-written by the re-import.
- **`LFGameplay/Public/LFPlayerController.h` / `Private/LFPlayerController.cpp`**:
  - `PlayUiSound()` (private): no-op unless `IsLocalController()`; lazily loads
    `/Game/Audio/S_UI.S_UI` if `UiClickSound` is null; plays `PlaySound2D(this, UiClickSound,
    SfxVolume * 0.6f)` when `FLFClientSettings::GetSfxVolume() > 0` (Sound: Off silent).
  - `UiClickSound` loaded in `BeginPlay` for the local controller.
  - `PlayUiSound()` inserted at the top of the 20 panel `Open*`/`Close*` functions: Trade, Chat,
    Settings, Inventory, Map, Crafting, Social, CharacterSheet, Settlement, Mission (the
    `Toggle*` functions call these, so key toggles are covered too). `OpenMainMenu`/`CloseMainMenu`
    are not hooked (the front-end is not a gameplay panel).
  - Presentation only; no replicated or gameplay state touched.
- **`Documentation/ASSET_LICENCES.md`**: audio entry -> twelve original synthesized WAVs with
  `S_UI` listed.

## Verification (executed 2026-12-29)

- **Import**: 12/12 assets imported, no Python error (`.git/import_audio_r122b.log`; the first
  attempt's editor process was killed by my 280 s timeout while the machine was slow and was not
  used - the retry ran to completion).
- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 859.43 s, Game Succeeded 112.34 s, exe
  **22:04:30**, exit 0. (The build included the other agent's T-160 Beacon of Hope + check G.)
- **Automation**: **Found 10 automation tests, 10 Success / 0 Fail** (`.git/automation_r122.log`).
- **2-client harness** (`.git/harness_r122.md`, 100 s): **26/26 gates PASS**, server authority
  **19 passed / 0 failed**. No gameplay logic was changed by this task (a client-local sound call
  on panel open/close); the panel probe gates drive toggle keys which go through the same
  Open/Close functions.

## Limits / notes

- **Not audibly verified**: all runs use `-nosound`; no listening test exists. Evidence is the
  imported asset, the load path, the 20 call sites (code review) and the automation/harness
  regression runs.
- One tick for every panel open/close; button clicks inside panels (craft, buy, trade buttons,
  settings presets) do not play it. Switching panels while another is open can play two ticks
  (close + open), e.g. OpenInventory calling CloseMission.
- The UI tick volume is fixed at 0.6 x SfxVolume (no separate UI volume slider).
- No automated test asserts the tick is played (no UI/audio automation hook).
- The 20 insertions were made by a regular expression over the `Open*/Close*` definitions and
  spot-checked (`PlayUiSound` appears 21 times: 20 calls + the definition); a new panel function
  must add its own call.
