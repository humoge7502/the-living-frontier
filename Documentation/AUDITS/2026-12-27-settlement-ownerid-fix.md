# KI-026 fixed — settlement ownership keyed on a stable id (2026-12-27)

Follow-up to `2026-12-27-settlement-registry-verified.md`, which recorded the founder-only
territory rule as working but flagged that ownership keyed on the player's **display name**.

## The defect

`FLFSettlement::FounderName` held the player's display name and the permission check compared
against it. Two consequences, both silent:

- **Collision.** Two players with the same display name were the same owner, so one could build
  inside the other's settlement — exactly the griefing the rule was added to prevent.
- **Orphaning.** A rename would lock the founder out of their own settlement, since the stored
  name no longer matched.

This mattered most because it was the next thing to be persisted: baking a display name into
save data would have made the wrong identifier permanent and required a migration to fix.

## The fix

- `FLFSettlement` now carries **`OwnerId`** (the permission key) and keeps `FounderName` for
  display only. Permissions never read the display name.
- `OwnerId` reuses `ULFPersistenceComponent::MakeCharacterId`, the derivation persistence already
  uses — one canonical identity rather than a second, subtly different one.
- `CanBuildAt` refuses an **empty** owner id outright, so a pawn whose identity has not resolved
  yet can never be mistaken for the owner.
- `RegisterStructure` refuses to found a settlement with an empty owner id, rather than writing a
  record nobody could ever extend.
- Check 8 now asserts three things: founder allowed, a *different valid-looking* id refused
  (`char_intruder`, not an empty string, so the owner comparison is what is under test), and an
  empty id refused.

## Evidence

```
Build.bat LivingFrontierEditor Win64 Development   Result: Succeeded
Build.bat LivingFrontier Win64 Development         Result: Succeeded
RunUAT BuildCookRun -cook -nocompile -nopackage    BUILD SUCCESSFUL
```

2 clients, 40 s (`2026-12-27-owner-id-2client.md`) — all six gates PASS, authority `7 passed,
0 failed`. Server log:

```
LF Settlement: 'settlement_1_1' founded by 'Krishna-81EB8CE19089' at V(X=81.92, Y=57.36, Z=300.00).
authority check 8 pass - settlement 'settlement_1_1' owned by 'Krishna-81EB8CE19089'
    (char_Krishna-81EB8CE19089); founder may build, an intruder and an empty id are refused.
authority self-check complete - 7 passed, 0 failed.
```

The bracketed `char_Krishna-81EB8CE19089` is the permission key; the name beside it is display
only. Check count stayed at 7 with 0 failures, so this is a behaviour change under the existing
check rather than a new check quietly passing.

## What is still true

- **`MakeCharacterId` derives from the PlayerState name**, so it is stable across renames only in
  the sense that the *name at save time* is the input. Two accounts that pick the same name still
  collide, because the name itself is the source. Truly spoof-proof ownership needs the Nakama
  user id plumbed through to the pawn; that is not done, and this fix does not claim it.
- Settlements and structures remain **unpersisted** (KI-020) — now safe to persist, since the key
  is no longer a display name.
- Single role (founder). No members, guilds, invites or transfer.
