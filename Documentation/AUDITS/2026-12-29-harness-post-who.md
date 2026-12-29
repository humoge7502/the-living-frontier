# 2026-12-29 - Two-client harness re-run on the post-`/who` build (26/26)

## Why

The chat `/who` local command (T-132) and the build self-check A wait fix (T-129) were built into
`Game/Binaries/Win64/LivingFrontier.exe` at 09:15:28 local time, but the most recent two-client
harness evidence (`.git/harness_r113.md`) was recorded on the pre-`/who` executable. This run
re-establishes the regression baseline on the current executable: one listen server plus two
independent ephemeral-identity clients, 100 s of runtime.

## Result - 26/26 gates PASS

- Command: `Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -ReportPath .git/harness_r114.md`
- Report: `.git/harness_r114.md` (started 2026-12-29 09:32:04 local; 34 lines)
- Verdict line: `**Verdict: all checks passed.**`
- Client count / replication: 2 `Join succeeded` events; client 1 tick 111, client 2 tick 112.
- Server authority: **17 passed, 0 failed** (includes build checks A-D, 3 demolish checks, missions
  and the chat archive restore).
- Notable gates re-confirmed on this executable: client inventory writes refused (2/2), client->server
  RPC harvest, demolish, trade offer/accept/cancel and accept wire probes, chat wire probe + chat
  validation refusals, sprint wire probe, settings panel/quality preset, and all ten panel
  open/close probes (main menu, inventory, map, social, character sheet, settlement, HUD scale
  accessibility, mission, crafting, settings).
- Build self-check A logged `world document loaded (3 structure(s) restored at boot)` and the
  self-check completed `4 passed, 0 failed (world save seq 1924)` - the KI-036 wait path was not
  needed on this run.
- No `FAIL` rows in the report.

## Scope / limits

- This is the listen-server co-op harness (editor-less `-lfautotest` server executable, no Win64
  Server target exists - KI-007), not a dedicated-server or MMO-scale test.
- Two clients only; 5/10/15-client results are recorded separately (T-123/124/125).
- `/who` itself is covered by the Unreal automation test `LivingFrontier.Chat.WhoCommand`; the
  harness does not type the command in the chat widget (no harness gate for local chat commands).
- The run happened while the other agent had an uncommitted `LFAutoTestReporter.cpp` edit in the
  working tree; the executable under test was the 09:15:28 build, i.e. the tree at T-132 plus
  T-130/T-131. Their subsequent discovery self-check change is not part of this evidence.
