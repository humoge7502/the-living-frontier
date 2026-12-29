# 2026-12-29 - Mission-chain contract test and KNOWN_ISSUES truthfulness cleanup

## Why

- The Frontier Contracts chain (`ULFMissionComponent::GetMissionDefs`) stores its ids in every
  character document (`missions`, backend-validated as safe ids `[A-Za-z0-9_-]{1,40}`, no
  duplicates). Five contracts are now authored and completion is persisted; nothing tested that
  the chain data itself stays valid (unique safe ids, strictly ordered prerequisites, positive
  rewards, a completion predicate each, the expected final id).
- The KNOWN_ISSUES header states "Open issues only, kept truthful. Resolved items move to the
  table at the bottom", but four rows whose own text records their resolution were still in the
  **Open** table: KI-018 (account-backed identity, recovered), KI-020 (world persistence),
  KI-025 (trade UI/wire gates) and KI-026 (settlement ownership id). Leaving them there
  overstated the open-defect list.

## What changed

**New `Game/Source/LFGameplay/Private/LFMissionChainTest.cpp`**: Unreal Automation test
`LivingFrontier.Missions.ChainContract` (pure - reads the static defs; no character/world):

- at least five contracts; every id non-empty, unique, and a safe persisted id
  (`[A-Za-z0-9_-]{1,40}`, the backend `validatePayload` rule);
- every contract has a title, an objective and a completion predicate, and pays positive
  credits and XP;
- the first contract has no prerequisite and each later contract's prerequisite is exactly the
  previous contract (strict chain);
- the chain ends with `mission_long_survey` ("The Long Survey").

**`Documentation/KNOWN_ISSUES.md`**:

- Moved **KI-018, KI-020, KI-025, KI-026** from the Open table to the Resolved table, keeping
  their full text (including the residual limits each records) and adding a "moved from the open
  table 2026-12-29 - evidence in the issue text" note in the Closed-by column.
- **KI-023** (2/5/10-client gates pass but no load/performance numbers; 25-client needs more
  RAM) stays Open, as does KI-035 / KI-036 (intermittent harness/probe and the build-check-A
  load race), KI-028, KI-007 etc.

## Verification (executed 2026-12-29)

1. **Builds**: Editor `Result: Succeeded` 46.04 s. The Game target's first link attempt failed
   with `LNK1104: cannot open file ...LivingFrontier.exe` (the concurrent agent's build was
   using the exe at the same moment; the failed link left no exe); after the processes cleared,
   the retry succeeded (`Result: Succeeded`, 9.20 s, exe 07:54:04).
2. **Automation** (`UnrealEditor-Cmd ... -ExecCmds="Automation RunTests LivingFrontier; Quit"`,
   `.git/automation_r110.log`): `Found 8 automation tests` -> **8 Success / 0 Fail**:
   `LivingFrontier.Missions.ChainContract` (new), `LivingFrontier.Client.LookSensitivity`,
   `LivingFrontier.Chat.MuteLocalCommands`, `LivingFrontier.Chat.MutePersistence`,
   `LivingFrontier.Chat.TranscriptMuteFilter`, and the three `LivingFrontier.Networking.*` tests.
3. **KNOWN_ISSUES structure**: after the move, the Open table lists 12 rows (KI-004, 005, 006,
   007, 028, 011, 012, 019, 023, 031, 035, 036) and the moved rows are contiguous at the end of
   the Resolved table (the separating blank line was removed so the Markdown table stays
   intact).

## Limits / notes

- The test checks the authored definitions only; it does not evaluate completion predicates
  (those are exercised at runtime by the headless self-check / the persisted guest character
  evidence in T-097) and does not test persistence round-trips (backend mission smoke + T-097).
- Moving KI rows is documentation truthkeeping: the underlying residual limits (guest bridge,
  no save-on-shutdown window, trade panel not driven by a human, settlement id derived from
  PlayerState name) are unchanged and remain in the moved text.
- The other agent's T-120 (HUD compass beacon fragment) was committed during the build; the
  failed-then-retried link was a concurrency lock, not a code error.
