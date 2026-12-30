# 2026-12-31 - Guild leave probe timing: 2.5 s window vs a 3.0 s round trip (T-238)

## Why

The T-238 package (exe 01:51:40) packaged 2-client harness came back **28 PASS / 1 FAIL**:
`Guild panel create/leave round trip | FAIL | guild probe PASS - create + leave round trip on
the remote clients`. The client log of client1 shows the actual failure:

- `20.42.58.144` (server log) `LF BackendRpc: request 6 lf_guild_leave for pawn
  LivingFrontierCharacter_2147482079`
- `20.43.00.610` client1 `GUILD PROBE FAILED - leave round trip (status 'Leaving guild...'
  my guild 'Probe Guild [Q070C] - leader ... - 1 / 16 members')`
- `20.43.01.138` client1 `LF BackendRpc: reply 6 transport=ok (110 chars)` - the leave reply
  arrived ~3.0 s after the request, 0.5 s after the probe had already given up.
- client2 passed the same probe. 0 fatal/ensure; the other 28 gates passed.

The guild probe in `ALFAutoTestReporter::Tick` is stage-timed: leave is requested at 43.5 s
and checked at 46 s (a fixed 2.5 s window), market probe opens at 49 s. Under load a
lf_guild_leave round trip took 3.0 s.

## What changed (LFAutoTestReporter.cpp)

- Guild probe: stage 4 threshold 46.0 -> **48.5 s** (leave wait 2.5 -> 5.0 s); stage 5
  47.0 -> **49.5 s** (close panel + complete).
- Market probe shifted +2.5 s so both panels are never open at once: stage 0 49.0 -> 51.5,
  stage 1 51.5 -> 54.0, stage 2 54.0 -> 56.5, stage 3 56.5 -> 59.0, stage 6 57.0 -> 60.0.
- Comments updated.

Also noted for accuracy: the harness script has **29 gate rows** (27 original +
`Guild panel create/leave round trip` + `Market panel read round trip`). The other agent's
commit messages say "harness gate (28)" (T-235) and "harness gate 30" (T-237); the actual
report has 29. Not changed by me - just recorded.

## Verification (executed 2026-12-31 local)

- **Build Both OK**: Editor 64.23 s, Game 78.43 s, exe **02:22:39**.
- **2-client dev harness on exe 02:22:39** (`.git/harness_r144.md`, report 02:27:04):
  **29 PASS / 0 FAIL**. Guild gate PASS: both clients `guild probe PASS - create round trip`
  then `guild probe PASS - leave round trip` (`You left the guild...`); market probe PASS open
  (P) + browse read on both. **0** fatal/ensure in server/client logs. The market
  list/cancel was SKIPPED on client1 because it carried 0 Ferrite Shard ("market probe
  SKIPPED - list/cancel (carried Ferrite Shard 0, browse ok 1)") - no separate gate row for it.

## Limits

- The 5 s leave budget is a judgement call: a round trip longer than 5 s would still fail
  the probe (the previous real failure was 3.0 s).
- Fix verified on the dev pre-package exe; the repackage + packaged harness rerun is the next
  step (the `Dist\Windows` package built just before this fix has exe 01:51:40 and failed this
  gate once: 28/29).
- This is a test-probe timing fix, not a gameplay change: the guild leave itself completed
  (reply transport ok).
