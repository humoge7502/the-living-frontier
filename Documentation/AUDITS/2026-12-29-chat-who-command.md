# 2026-12-29 - Chat `/who` local command (list the players in the session)

## Why

The chat panel already answers local commands (`/mute`, `/unmute`, `/muted`, `/help`) without a
server round-trip. Players had no quick way to see who is in the session from the chat box -
the social panel (`O`) lists players, but typing `/who` in chat is the familiar convention. All
the data needed is already replicated to every client (the player controllers and their
PlayerState names), so this is purely a local, client-side command with no authority impact.

## What changed

**`Game/Source/LFGameplay/Public/LFChatWidget.h` / `Private/LFChatWidget.cpp`**:

- `ApplyLocalCommand` gained an optional `const TArray<FString>* OnlineNames = nullptr`
  parameter. A new branch handles `who` (case-insensitive): it writes
  `FormatWhoLine(*OnlineNames)` to the notice, or `The online list is not available.` when no
  names were supplied. The help text now mentions `/who`.
- New static helper `FormatWhoLine(Names)`: trims, drops empties and duplicates, and renders
  `Online (N): a, b, ...` (or `No players online.` when the list is empty).
- `SubmitCurrentText()` now builds the name list before calling `ApplyLocalCommand`: it iterates
  the replicated `PlayerControllerIterator`, prefers `PlayerState->GetPlayerName()`, falls back
  to the pawn name, and collects non-empty names. Everything stays local (nothing is sent to the
  server); the existing `/mute` persistence save and transcript refresh still run after it.

**`Private/LFChatMuteTest.cpp`**: a fourth chat test `LivingFrontier.Chat.WhoCommand`:
`/who` is consumed locally with names, the line starts with `Online (2):` and contains both
names, duplicates/blanks are dropped, no names gives `No players online.`, `/who` without a list
is still consumed and explains the list is unavailable, `/help` mentions `/who`, and ordinary
"who is online?" text is not treated as a command.

## Verification (executed 2026-12-29)

1. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 53.90 s,
   Game `Result: Succeeded` 27.59 s (exe 09:15:28).
2. **Automation** (`UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"`,
   `.git/automation_r113.log`): `Found 9 automation tests` -> **9 Success / 0 Fail**: new
   `LivingFrontier.Chat.WhoCommand` plus the other 8.
3. **2-client 100 s harness** run earlier in the same round (before this change):
   **26 gates PASS / 0 FAIL**, authority 17/0 (`.git/harness_r113.md`) - confirms the KI-036 wait
   fix did not regress the session gates. The `/who` change is chat-widget-only and was not
   re-run through the harness; its logic is covered by the automation test.

## Limits / notes

- `/who` lists the player controllers the client currently knows about; it does not query
  Nakama for offline/other-server players and there is no party/guild presence data. Names are
  the PlayerState display names (the same list the social panel shows), not account e-mails.
- The list is a snapshot of replicated controllers at the moment the command is typed; a player
  joining a moment later appears after the next `/who`.
- No auto-refresh / persistent "who" panel; no clickable names.
- No harness gate exercises `/who` (the chat wire/validation gates test `ServerSay`, not the
  widget's local command path).
