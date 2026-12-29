# ACCESSIBILITY — THE LIVING FRONTIER

Scope: this document states what the shipped C++ UMG interface does today and what it does NOT do.
Nothing here claims WCAG conformance; the UI is a game HUD, not a web surface.

## Implemented today

| Area | What exists | Evidence |
|---|---|---|
| HUD scaling | Settings panel → ACCESSIBILITY: `HUD size: Normal` (1.0) and `HUD size: Large` (1.3). Value is stored in `GGameUserSettingsIni` under `[LFAccessibility] HudScale`, clamped to 0.75–2.0, applied as render scale around the top-left pivot. | `ULFGameHUDWidget::GetHudScale/SetHudScale/ApplyHudScaleNow`; harness gate "HUD scale accessibility" (applied 1.3 then restored 1.0 on both clients, 2026-12-28). |
| Mouse-look sensitivity | Settings panel -> ACCESSIBILITY: `Look speed: Slow (0.5x)`, `Normal (1.0x)`, `Fast (1.75x)`. Multiplier stored in `GGameUserSettingsIni` under `[LFAccessibility] LookSensitivity` (clamped 0.25-2.5, default 1.0), applied to the local pawn's Turn/LookUp input (base 2.2 x sensitivity), client-local and non-replicated. | `FLFClientSettings`; Unreal automation test `LivingFrontier.Client.LookSensitivity` (6/6 automation tests pass); settings panel + HUD scale gates pass in the 2-client harness 26/26 (`.git/harness_r106b.md`). |
| Sound volume | Settings panel -> SOUND VOLUME: `Sound: Off`, `Sound: Low (35%)`, `Sound: Full (100%)`. Volume is stored in `GGameUserSettingsIni` under `[LFAudio] SfxVolume` (clamped 0-1, default 1), scales the local player's one-shot sounds (harvest, discovery chime, scan ping, denied, build) and the looping ambience (re-applied live via `ApplySfxVolumeNow`). The previously unused `S_Build` asset is now played when the replicated structures-built count rises. | `FLFClientSettings`; Unreal automation test `LivingFrontier.Client.LookSensitivity` (includes SFX volume checks, 7/7 pass); 2-client harness 26/26 (`.git/harness_r108.md`), settings panel and HUD scale gates pass. |
| Keyboard controls | WASD move, mouse look, Shift sprint, Space jump, E interact, F scan, B build, X demolish, I inventory, M map, C crafting, O social, K character sheet, N settlement overview, L missions, J survey archive, H use a Field Medkit, Enter chat, Escape settings/close, and the `Trade` input action for the trade panel. | Key bindings in `ALFPlayerController::SetupInputComponent` / `ALivingFrontierCharacter::SetupPlayerInputComponent`; panel probes dispatch the same input events the key does. |
| Rebindable panel shortcuts | Settings panel -> PANEL SHORTCUTS: seven rebind buttons (Inventory, Map, Crafting, Social, Character sheet, Settlements, Missions). Click a button, then press the new key; Esc cancels. Keys are stored in `GGameUserSettingsIni` under `[LFControls]` (defaults I/M/C/O/K/N/L). Free keyboard keys are accepted; gameplay/menu keys (Escape, Enter, Tab, WASD, Shift/Ctrl/Alt, Space, E, F, B, X, J, T, H), mouse buttons, gamepad buttons and a key already used by another panel are refused with an inline message. `Reset panel shortcuts to defaults` restores all seven. Rebinding only changes which key toggles the local panel on this client (applied immediately through `ALFPlayerController::RebindPanelShortcutKeys`). | `FLFClientSettings::GetPanelKey/SetPanelKey/ResetPanelKeys`; Unreal automation test `LivingFrontier.Client.PanelKeyBindings` (10/10 automation tests pass); harness panel probes press the configured key and pass with defaults (26/26, `.git/harness_r115.md`). |
| Text-first UI | Every panel is built from `UTextBlock`/`UBorder`/`UVerticalBox` widgets with explicit font sizes (10–24 pt) and a high-contrast light-on-dark palette. The HUD prints numeric values as text (health, stamina, credits, ferrite) rather than relying on colour alone. | `ULFGameHUDWidget`, `ULFSettingsWidget`, etc. |
| Chat readability | Chat lines are normalised (whitespace collapsed, control characters removed) and capped at 160 characters; the transcript keeps the last 8 lines. | `ALFChatRelay::Submit` / `Normalize`, refusal self-check gate. |
| Readable state | The HUD persistence line reports `saved seq N` / `offline: ...`; interaction prompts name the key and the resource. | `ULFGameHUDWidget`, harness prompts. |

## Not implemented (open accessibility work)

- **Partial input remapping only**: the seven panel shortcuts (I/M/C/O/K/N/L by default) are rebindable in Settings -> PANEL SHORTCUTS; movement, sprint, jump, interact, scan, build, demolish, medkit, archive, chat, trade and menu keys are not remappable, and there is no controller/gamepad navigation or glyph prompts.
- **No per-element font size** — only the global HUD render scale.
- **No colour-blind / high-contrast presets**, no reduced-motion option, no options to disable screen shake or flashes.
- **No screen-reader support or narrated prompts**, no captions/subtitles (there is no voiced content).
- **No localisation** — English only; all strings are inline `TEXT(...)` literals.
- No user testing with assistive technology has been performed.

## Acceptance criteria for closing the gaps

1. A player can complete the gather → craft → build loop using keyboard only, and optionally a gamepad.
2. Every control used in play is listed in Settings → CONTROLS and can be remapped from the settings UI.
3. Colour-blind and high-contrast HUD presets can be selected and are persisted; the chosen preset is verified by a probe.
4. Localisation-ready string handling exists before any non-English text is claimed.

## How to verify what exists

- Win64 build, then 2-client harness: `Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100` — the "HUD scale accessibility" gate must PASS.
- Settings panel open/close and quality preset gates in the same run.
