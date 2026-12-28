# 2026-12-29 - Chat mute list persists across sessions

## Why

The client-local chat mute commands (`/mute`, `/unmute`, `/muted`, `/help`, T-100) hid a
speaker's lines only for the current session: the `TSet<FString> MutedSpeakers` lived on the
chat widget and was lost when the process ended. A player who muted someone had to repeat it
every launch. This stores the mute list as a client preference, next to the identity and HUD
scale in `GGameUserSettingsIni`.

## What changed

**`Game/Source/LFGameplay/Public/LFChatWidget.h` / `Private/LFChatWidget.cpp`**:

- New pure static helpers (testable without a widget):
  - `SerializeMutedSpeakers(Set)` - sorted, newline-separated, trimmed, lower-cased names,
    blanks and FRONTIER dropped, each name capped at 40 chars.
  - `ParseMutedSpeakers(Stored, Out)` - tolerant parse (`ParseIntoArrayLines`, blank lines,
    CRLF, extra spaces, mixed case), lower-cases, skips blanks and FRONTIER, resets the set.
- `NativeConstruct` calls `LoadMutedSpeakersFromConfig()` which reads `[LFChat] MutedSpeakers`
  from `GConfig` (`GGameUserSettingsIni`).
- After each local `/...` command in `SubmitCurrentText`, `SaveMutedSpeakersToConfig()` writes
  and flushes `[LFChat] MutedSpeakers` (only when `GConfig` exists).
- Mute state stays **client-local**: nothing is sent to the server, the server's relay and
  archive are untouched, and a muted player is not blocked from speaking.

**`Private/LFChatMuteTest.cpp`**: third Unreal Automation test `LivingFrontier.Chat.MutePersistence`
- sorted serialisation with trimming/lower-casing/FRONTIER exclusion, round trip, tolerant
  parsing (CRLF, blanks, mixed case, FRONTIER skipped), empty stored value clears the set, empty
  set serialises to "".

**`Documentation/KNOWN_ISSUES.md`** KI-028 updated: the local mute now persists in
`GameUserSettings.ini` (`[LFChat] MutedSpeakers`); still display-only for the muting client,
keyed on display name, per install, and no reporting/blocking/server moderation UI.

## Verification (executed 2026-12-29)

1. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 100.49 s,
   Game `Result: Succeeded` 68.72 s, exe written 02:22:25 (tree at T-110; the other agent
   committed the reporter-only T-110 while the build was running; my changes are the three
   chat files).
2. **Automation** (`UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"`,
   `.git/automation_r107.log`): `Found 7 automation tests` -> **7 Success / 0 Fail**:
   `LivingFrontier.Chat.MutePersistence` (new), `LivingFrontier.Chat.MuteLocalCommands`,
   `LivingFrontier.Chat.TranscriptMuteFilter`, `LivingFrontier.Client.LookSensitivity`, and the
   three `LivingFrontier.Networking.*` tests.

## Limits / notes

- The persisted list lives in the local `GameUserSettings.ini` (`[LFChat] MutedSpeakers`):
  it is per install/profile, not synced to the account or other machines, and stored as plain
  lower-cased display names (the same key the mute set uses) - a player who renames a pilot is
  not muted under the new name.
- The config write is not exercised by an automation test (only the pure serialise/parse
  functions are); the widget load/save paths compile and are called on construct and after a
  local command. No harness run was repeated for this change (the chat widget is not covered by
  a harness gate beyond the relay's chat wire/validation probes).
- The new test writes no shared state; it does not touch `GConfig`.
- Still no in-game moderation action for the muted player, no report/block flow, no channel
  scoping (KI-028 remains open).
