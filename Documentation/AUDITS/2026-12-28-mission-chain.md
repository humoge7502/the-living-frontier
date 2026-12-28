# 2026-12-28 - Server-authoritative mission chain with one-time rewards and persisted completion (T-066)

## Why

Phase 8 (missions, narrative, discovery) had no mission system at all: only the HUD onboarding
checklist and the discovery journal existed. This adds the first real mission chain to the
Landing Basin vertical slice.

## The chain (authored in `ULFMissionComponent::GetMissionDefs()`)

| # | Id | Title | Objective (server-owned state) | Requires | Reward |
|---|---|---|---|---|---|
| 1 | `mission_first_light` | First Light | survey 1 discovery site (`GetDiscoveryCount() >= 1`) | - | +25 credits, +40 XP |
| 2 | `mission_foothold` | Foothold | build 1 structure (`GetStructuresBuilt() >= 1`) | 1 | +40 credits, +60 XP |
| 3 | `mission_cartographer` | Cartographer's Ledger | survey 3 discovery sites | 2 | +50 credits, +100 XP |
| 4 | `mission_frontier_steward` | Frontier Steward | build 3 structures and reach level 2 | 3 | +80 credits, +150 XP |

Objectives read only state the server already owns and replicates (discovery count, structures
built, progression level), so a client cannot claim a completion. The chain is strictly ordered.

## Implementation

- **`ULFMissionComponent`** (new, `LFGameplay/Public|Private/LFMissionComponent.h/.cpp`) is a default
  subobject of `ALivingFrontierCharacter` (`MissionComponent`, getter `GetMissions()`). It ticks
  every 0.5 s on the server, walks the chain in order, and when a mission is eligible and its
  objective is met:
  - adds the id through `ALivingFrontierCharacter::AddCompletedMission` (server-only; safe ids,
    max 64, no duplicates, marks persistence dirty),
  - grants the credit reward (`AddCredits`) and XP reward (`AwardXp`),
  - logs `LF Mission: '<Title>' (<id>) completed by <pawn> -> +<credits> credits, +<xp> XP.`
  The completed-id guard is what prevents a mission from paying twice; a replayed evaluation
  skips the id.
- **Character replication:** `UPROPERTY(ReplicatedUsing = OnRep_Missions) TArray<FString> CompletedMissions`
  (`DOREPLIFETIME`), `MaxMissions = 64`, plus `HasCompletedMission`, `AddCompletedMission`,
  `RestoreMissions` and `GetCompletedMissions`. Clients can read missions for UI; writes are
  authority-only.
- **Persistence:** `ULFPersistenceComponent::BuildDocument` writes `OutDoc.Missions` and
  `ApplyDocumentToOwner` calls `Character->RestoreMissions(Doc.Missions)` after the journal.
  `FLFNakamaCharacterDoc` gained `TArray<FString> Missions`; `SerializeCharacterDoc` sends
  `"missions": [...]` and `DeserializeCharacterDoc` reads it (absent -> empty, old saves still load).
- **Backend (`Backend/nakama/index.js`):** `validatePayload` accepts optional `missions` (array of
  safe ids `[A-Za-z0-9_-]{1,40}`, no duplicates, at most 64 -> `invalid_missions`,
  `invalid_mission_id`, `duplicate_mission_id`, `missions_too_large`); normalises absent to `[]`
  and `saveCharacter` stores `missions` in the character record. The backend only shape-checks:
  whether a mission is earned is the game server's decision.
- **Tests:** new `Tests/Integration/nakama_missions_smoke.mjs` (11 checks) added to
  `Tests/run_backend_suites.mjs` (default suites are now 6 files / 123 checks: persistence 21,
  economy 18, trade 43, characters 22, missions 11, authorization probe 8).

## Evidence (executed)

- `node --check Backend/nakama/index.js` ok; Nakama restarted; persistence smoke still 21/21.
- `node Tests/Integration/nakama_missions_smoke.mjs` -> **11 passed, 0 failed**:
  a document with `missions: ['mission_first_light','mission_foothold']` saves and round-trips in
  order; a save without `missions` is accepted and stores `[]`; a later save with missions works;
  duplicate ids (`duplicate_mission_id`), unsafe id (`invalid_mission_id`), non-array
  (`invalid_missions`) and 65 entries (`missions_too_large`) are refused; the stored document is
  unchanged after the refused saves; unauthenticated HTTP RPC returns 401.
- Editor and Game targets built green (`Build.bat ... Result: Succeeded`).
- Headless `-lfautotest` on the dev binary (`Game\Binaries\Win64\LivingFrontier.exe "LandingBasin"
  -lfautotest -nullrhi ...`, log `.git/mission_test.log`):
  ```
  Persistence ready for char_Pilot-9A740E53 (new character)
  LF Mission: 'First Light' (mission_first_light) completed by LivingFrontierCharacter_2147482420 -> +25 credits, +40 XP.
  LF Mission: 'Foothold' (mission_foothold) completed by LivingFrontierCharacter_2147482420 -> +40 credits, +60 XP.
  LFAutoTest SERVER: build self-check complete - 4 passed, 0 failed (world save seq 1501).
  ```
  (The new guest character had no surveys at first; the discovery self-check earned First Light,
  and the authority/build self-checks produced a structure for Foothold. Cartographer's Ledger
  needs 3 surveyed sites and did not complete on this fresh character.)
- Postgres after that run: `char_Pilot-9A740E53` seq 5, credits 110, level 3, xp 850,
  `missions = ["mission_first_light", "mission_foothold"]` - rewards and completions persisted.
- Second headless run with the same install identity (log `.git/mission_test2.log`):
  ```
  LF restored 1 discovery site(s) for LivingFrontierCharacter_2147482420
  LF restored 2 completed mission(s) for LivingFrontierCharacter_2147482420
  Restored char_Pilot-9A740E53: 1 stack(s), scanner=yes, credits=110, level=3 xp=850, seq 5
  Persistence ready for char_Pilot-9A740E53 (loaded seq 5)
  ```
  and **no** `LF Mission:` completion lines - completed missions were restored and not re-awarded.

## Limits

- **No player-facing mission panel yet.** Mission completion is logged and replicated
  (`GetCompletedMissions()` / `HasCompletedMission()`), but there is no mission-log widget; the
  other agent's HUD milestone objectives (T-065) are a separate feature. A mission/journal panel
  is the natural next step.
- No mission failure/expiry, repeatable missions, timers, narrative dialogue, or cooperative
  (party) participation; each character progresses independently.
- Rewards are credits + XP only; no items or unlocks.
- Evaluation is a 0.5 s server poll, not event-driven.
- Backend accepts any safe mission id list from the owning account (shape-only). A modified client
  could store invented ids in its own document; it gains nothing because rewards are granted only
  by the authoritative game server and `RestoreMissions` only restores ids (no rewards on load).
- Not covered by the two-client harness gates or a UI probe yet.
