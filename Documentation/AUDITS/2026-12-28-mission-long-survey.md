# 2026-12-28 - Fifth contract ("The Long Survey") and fresh-stack backend regression

## Why

The Frontier Contracts chain stopped at "Frontier Steward" (build 3 structures and reach level 2).
A persistent player who had finished all four contracts (the development guest
`char_Krishna-81EB8CE19089` had `first_light`, `foothold`, `cartographer`, `frontier_steward`)
had no further progression in the mission system. This adds the next step in the same
server-authoritative chain and verifies it end-to-end against a real persisted character.

Separately, the backend suites were re-run on a fresh, isolated compose stack (CI-style) after
all recent server changes, because the last full run predated the mission/world-event/chat work.

## What changed

**`Game/Source/LFGameplay/Private/LFMissionComponent.cpp`**: added a fifth authored mission to
`GetMissionDefs()`:

| Field | Value |
|---|---|
| Id | `mission_long_survey` |
| Title | The Long Survey |
| Objective | Survey 5 discovery sites and reach level 5 |
| Prerequisite | `mission_frontier_steward` (the chain stays strictly ordered) |
| Rewards | +100 credits, +200 XP (one-time, server-granted) |
| Completion test | `GetDiscoveryCount() >= 5 && GetProgressionLevel() >= 5` |

**`Game/Source/LFGameplay/Private/LFMissionWidget.cpp`**: the `L` panel now prints live progress
for the new contract: `surveyed N/5 sites, level N/5`.

**`Documentation/CHARACTER_BIBLE.md`**: now lists all five contracts with objectives and rewards.

The completion test reads only server-owned, replicated progress (discoveries and progression
level), exactly like the existing four contracts; no client input was added. The completed list
already persists (the backend accepts up to 64 safe mission ids), so no persistence schema or
backend change was needed.

## Verification (executed 2026-12-28)

1. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 145.33 s,
   Game `Result: Succeeded` 33.13 s, exe written 22:36:21.
2. **First standalone headless session** (`.git/r102_mission.log`, listen server, `-lfautotest
   -lfephemeralidentity`, ~70 s), using the persisted guest character
   `char_Krishna-81EB8CE19089` (which already had 4 completed missions):
   - `LF restored 9 discovery site(s) ...`
   - `LF restored 4 completed mission(s) ...`
   - `LF Mission: 'The Long Survey' (mission_long_survey) completed by LivingFrontierCharacter_2147482358 -> +100 credits, +200 XP.`
   - the session saved: `Save OK ... saved seq 371`, then `saved seq 372`
   - **PostgreSQL**: `lf_character` `char_Krishna-81EB8CE19089` row now has
     `missions = ["mission_first_light","mission_foothold","mission_cartographer","mission_frontier_steward","mission_long_survey"]`,
     seq 372, credits 1409 (the +100 landed), level 77.
   - no `Error:`/`Fatal`/ensure lines.
3. **Second standalone headless session** (`.git/r102_mission2.log`): logs
   `LF restored 5 completed mission(s)` and **no** `LF Mission:` completion line - the reward is
   not paid again and all five ids survive a restart.
4. **Backend regression on an isolated fresh stack** (project `lfci`, alternate ports; started
   from `.git/ci_fresh_compose.yml`, `node Tests/run_backend_suites.mjs --world
   http://127.0.0.1:17350 defaultkey`, then `docker compose ... down -v`):
   - `TOTAL: 9 suite(s) passed, 0 failed` - persistence, economy, trade, characters, missions,
     world smoke (15), world-event smoke, chat smoke (12), authorization probe (8).
   - The stack was removed (`Network lfci_default Removed`, `Volume lfci_postgres_data Removed`);
     the dev stack (`livingfrontier-nakama-1`/`postgres-1`) stayed healthy, `/healthcheck` 200.
   - `node --check Backend\nakama\index.js` exit 0.

## Limits / notes

- The fifth contract was verified on one existing developer character (restored state, then a
  second session). A brand-new player would have to complete the earlier four first; that path
  was not re-run here (the earlier T-066 evidence covered the first four on fresh characters).
- The backend suites ran locally on an isolated stack, not as a GitHub Actions run; the
  `unreal-build` CI job is still disabled.
- The mission panel's new progress line compiles and is reached by the existing panel code path,
  but this round did not re-run the 26-gate harness; the previous round's run was 25/26 with the
  only failure being another agent's in-flight demolish-probe WIP (T-096 audit).
- The 5-mission design is a chain extension, not new narrative content (no dialogue/NPC giver).
