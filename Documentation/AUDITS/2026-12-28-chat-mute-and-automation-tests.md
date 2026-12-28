# 2026-12-28 - Client-local chat mute commands and Unreal automation tests

## Why

KI-028 lists anti-harassment controls as missing: chat had no mute/report/block. The chat relay
is server-authoritative by design (speaker names, length, rate) and the full transcript is
rendered by `ULFChatWidget` from the replicated lines. This adds the smallest real
anti-harassment control a player can use from the chat box - a local mute list - plus unit
tests, without giving clients any authority over what the server publishes.

## What changed

**`Game/Source/LFGameplay/Public/LFChatWidget.h` / `Private/LFChatWidget.cpp`**:

- Chat lines that start with `/` are now consumed locally and are **never sent to the server**
  (previously they were ordinary chat text, subject to the relay's normal validation).
- Local commands (case-insensitive, name may be quoted for display names containing spaces):
  - `/mute <name>` - adds the speaker (stored lower-case) to this client's mute set and shows
    a confirmation notice; `/mute FRONTIER` is refused because world announcements must not be
    hideable.
  - `/unmute <name>` - removes it (reports when the name was not muted).
  - `/muted` - lists the muted names (sorted).
  - `/help` - lists the commands.
  - Any other `/...` line is reported as an unknown command and is still not sent.
- `BuildTranscript()` hides lines from muted speakers; **FRONTIER announcements are never
  hidden**. When every recent line is hidden it says so instead of showing a blank panel.
- Two static pure functions hold the logic (`ApplyLocalCommand`, `BuildTranscript`), so the
  automation tests exercise the real code without creating a widget. The instance method
  `SubmitCurrentText()` calls them and `RefreshTranscript()` prepends the last notice.
- The hint line now documents `/mute`, `/unmute` and `/help`.
- Mute state is **client-local and per session** - nothing is sent to the server, nothing is
  persisted, and it only hides the speaker from this client's chat panel (not the HUD, which
  does not display chat lines, and not other players).

**`Game/Source/LFGameplay/Private/LFChatMuteTest.cpp`** (new): two Unreal Automation tests
(`LivingFrontier.Chat.MuteLocalCommands`, `LivingFrontier.Chat.TranscriptMuteFilter`) covering
ordinary text passthrough, mute/unmute/listing, case-insensitivity, quoted names, empty-argument
usage, refusal to mute FRONTIER, unknown slash commands, that FRONTIER announcements survive
muting, all-hidden and empty-transcript messages, and names containing spaces.

## Verification (executed 2026-12-28)

1. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 50.33 s,
   Game `Result: Succeeded` 52.01 s (exe 23:14:04); after the parser fix: Editor 36.34 s,
   Game 18.84 s (exe 23:19:26).
2. **Automation tests** (`UnrealEditor-Cmd.exe LivingFrontier.uproject -ExecCmds="Automation
   RunTests LivingFrontier; Quit" -unattended -nullrhi -nosplash -nopause -log`, log
   `.git/automation_r103b.log`): `Found 5 automation tests` -
   **5 Success / 0 Fail**: `LivingFrontier.Chat.MuteLocalCommands`,
   `LivingFrontier.Chat.TranscriptMuteFilter` (new) and the three existing
   `LivingFrontier.Networking.*` tests (baseline run `.git/automation_base.log` was 3/3).
   - The first run (`.git/automation_r103.log`) was **4/5**: `MuteLocalCommands` failed because
     `FString::Split` leaves its out-parameters untouched when the separator is missing, so
     `/mute` (no argument), `/muted` and `/help` parsed as empty commands. Fixed by seeding
     `Command` with the whole body before splitting; the re-run passed 5/5.
3. **2-client 100 s harness** (`.git/harness_r103.md`, exe 23:19:26, built with the other
   agent's T-098 Beacon + demolish-probe fix and this change): **26 gates PASS / 0 FAIL** -
   both clients joined, authority 13/0, inventory write refusals 2/2, demolish probe PASS,
   trade/chat/sprint wire probes, all panel probes, HUD scale, mission panel, world-event chat
   announcement. This is the first clean 26/26 run after the demolish-probe regression noted in
   the T-096 audit (the exe predates T-099; the harness run is attributed to the 23:19:26 build).

## Limits / notes

- Mute is display-only for the muting client and is **not persisted**: it resets when the
  client restarts and does not block the muted player from saying anything; the lines still
  exist in the relay and in the archive. No report/block/moderation action exists yet, and the
  chat remains one global channel (KI-028 updated, still open).
- Hiding is by speaker display name (case-insensitive); a player who renames or uses a
  different pilot name is not muted - there is no account-level identity in the chat line
  today.
- This change does not add a UI button or settings entry; commands are typed in the chat box.
- Unit tests cover the pure logic only; the widget's key/focus flow is unchanged and not
  re-tested by automation (the 26-gate harness covers chat wire/relay behaviour, not the mute
  commands).
