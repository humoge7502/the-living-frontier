# 2026-12-28 - Frontier Contracts mission panel (L) and simulated-key probe gate (T-068)

Follows T-066 (`2026-12-28-mission-chain.md`), which added the server-authoritative mission
chain but noted "no player-facing mission panel yet".

## What was added

- **`ULFMissionWidget`** (`LFGameplay/Public|Private/LFMissionWidget.h/.cpp`, all-C++ UMG, same
  self-contained construction as the other panels): opened with **L**. It is a pure reader of
  replicated state - it renders `ULFMissionComponent::GetMissionDefs()` (the authored chain) and
  `ALivingFrontierCharacter::GetCompletedMissions()` / `HasCompletedMission`:
  - header `FRONTIER CONTRACTS`, `Completed N of 4 contracts`;
  - per mission: `[DONE]`, `[ACTIVE]` (prerequisite met) or `[LOCKED]`, title, objective, live
    progress from server-replicated counters (e.g. `surveyed 1/3 sites`, `structures built 0/3,
    level 1/2`), and the one-time reward (`+25 credits, +40 XP` ...);
  - refreshes every tick while open; collapsed otherwise.
- **`ALFPlayerController`**: `ToggleMission` / `OpenMission` / `CloseMission` /
  `IsMissionPanelOpen`, bound to `EKeys::L` in `SetupInputComponent`. ToggleMission closes any
  other open panel first; every other `Open*` function (trade, chat, settings, inventory, map,
  crafting, social, character sheet, settlement) closes the mission panel, and `HandleEscape`
  closes it before falling through to the settings panel.
- **`ALFAutoTestReporter`**: client probe fields `MissionProbeElapsed/MissionProbeStage` and a
  block at 31/32/33 s (after the HUD-scale probe, before the client tick log) that dispatches a
  real simulated **L** key through `PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::L,
  IE_Pressed/Released, ...))` -> `BindKey(EKeys::L)` -> `ToggleMission`, then asserts
  `IsMissionPanelOpen()` at the next tick, taps L again and asserts it closed:
  - `LFAutoTest CLIENT: mission probe PASS - mission panel opened.`
  - `LFAutoTest CLIENT: mission probe PASS - mission panel closed.`
- **`Tools/build-tools/multiplayer_harness.ps1`**: new gate `Mission panel open/close` that
  requires both PASS lines in the client logs and no `MISSION PROBE FAILED`.

## Verification (executed)

- Editor and Game targets built green (`Build.bat ... Result: Succeeded`, build logs
  `.git/build_r83_editor.log`, `.git/build_r83_game.log`; game exe 15:21:25).
- Two-client harness, 100 s (report `.git/harness_r83.md`): **25 of 25 gates PASS** -
  `[PASS] Mission panel open/close: mission probe PASS - opened and closed on both clients`,
  alongside all previous gates (2/2 joined, replication tick 127/127, authority checks 9/0,
  harvest/demolish/trade/chat/sprint probes, settings, menu, inventory, map, social, character
  sheet, settlement, HUD scale and crafting).
- Client logs (`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs/client1.log`, `client2.log`):
  ```
  LFAutoTest CLIENT: mission probe PASS - mission panel opened.
  LFAutoTest CLIENT: mission probe PASS - mission panel closed.
  LFAutoTest CLIENT: mission probe PASS - mission panel opened.
  LFAutoTest CLIENT: mission probe PASS - mission panel closed.
  ```
  (one open/close pair per client, 09:53:16-17 and 09:53:30-31 UTC).
- Server log from the same run: `LF restored 3 completed mission(s) for
  LivingFrontierCharacter_2147482358` - a returning character restored its persisted missions, so
  the T-066 persistence path is exercised across sessions by the harness too.

## Limits

- The probe asserts the widget's open/closed state through the real key-dispatch path; the
  **rendered text** of the panel is not asserted and no screenshot of it was inspected (model has
  no image input). Construction follows the same pattern as the other verified panels.
- The panel is read-only: there is no mission accept/abandon/claim interaction (missions complete
  automatically from server state; rewards are granted by the server at completion).
- `L` is a new hard-coded key binding (like C/O/K/N added before it); it is not in the remappable
  controls/settings list yet, and the menu/HUD controls hint line does not list L.
- Mission progress is per character; no co-op/shared progress and no narrative dialogue.
