# 2026-12-30 - Death/respawn feedback: replicated respawn counter + HUD "RESPAWNED at ..." toast (T-187)

## Why

A death is non-punitive and instant: `ALivingFrontierCharacter::DieAndRespawn` restores full
health and teleports the pawn in one call (to the nearest owned Aether Beacon, or the basin
spawn). The HUD never sees health reach 0 (it is restored in the same call), so the player got
no message at all saying they had died or where they respawned. This adds the missing feedback
(Phase 15 "Death and respawn", Gate E "important gameplay has feedback").

## What changed

- **`LivingFrontierCharacter.h/.cpp`**: `RespawnCount` (`int32`, `UPROPERTY(Replicated)`) and
  `LastRespawnKind` (`uint8`, `UPROPERTY(Replicated)`, 1 = Aether Beacon, 0 = basin spawn), both
  in `DOREPLIFETIME`; getters `GetRespawnCount()` / `WasLastRespawnAtBeacon()`; in
  `DieAndRespawn()` after `Health = GetMaxHealth();`: `LastRespawnKind = bRespawnedAtBeacon ? 1 :
  0; ++RespawnCount;`. No gameplay behaviour change.
  (These character hunks were swept into the other agent's T-182 commit `de56ef8` because the
  character file was in their staging set; they are in HEAD since then.)
- **`LFGameHUDWidget.h/.cpp`**: new state `RespawnCountSeen = -1` and `ShowRespawnToast(bool
  bAtBeacon)`. In `NativeTick` right after the health block: when the replicated `RespawnCount`
  rises, `ShowRespawnToast(Character->WasLastRespawnAtBeacon())` runs. The toast reuses the
  existing discovery-toast text widget (4 s): "RESPAWNED at your Aether Beacon\nHealth restored."
  or "RESPAWNED at the basin landing site\nHealth restored."; first tick only records the count
  (no toast for a restored value on join).
- **Docs**: registry row, CHANGELOG entry, this audit.

## Verification (executed 2026-12-30)

- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 61.73 s; Game Succeeded 66.16 s, exe **12:09:48**, exit 0.
- **Automation**: **Found 12 automation tests, 12 Success / 0 Fail** (`.git/automation_r128.log`).
- **2-client harness** (`.git/harness_r128.md`, exe 12:09:48): **17 PASS / 10 FAIL** - NOT cleared. All 10 failures chain from `Client->server RPC (KI-008) RPC PROBE FAILED - no authoritative harvest arrived after a client fired Interact() (harvests stayed 1)`. Server log: `LF ServerInteract: pawn 'LivingFrontierCharacter_2147482099' at V(X=-8991.74, Y=-5392.00, Z=-1560.87) resolved target 'none'` - the client pawns were at Z = -1560 / -844, i.e. **falling through the world**; the RPC probe's node is at Z=130. Passing: clients connected, net driver bound, replication, server authority **19/0**, client inventory writes refused, all panel/settings probes, HUD scale, world event chat announcement, discovery self-check 7/0, build 4/0, demolish 3/0 (server log). The fall-through comes from the other agent's **uncommitted terrain/art WIP** (`LFBlockoutGenerator.cpp` + `make_landing_basin.py` + new `SM_BasinTerrain`/`M_Terrain` assets) that was compiled into this exe - not from this change (the other agent''s T-186 commit message records the same 17/27 RPC-probe failure for exe 12:09:48). A harness pass on a clean tree with this change is still owed.
- Code path: server increments `RespawnCount` in `DieAndRespawn` (server-only); clients receive
  the replicated value; every client's HUD compares its cached value each tick and shows the
  toast when it rises.

## Limits / notes

- **Not verified in a running session**: `DieAndRespawn` is not triggered by the harness or the
  automation suite; the toast has been compile-checked and reviewed, not observed on screen.
  A test would need to kill the local player (or call DieAndRespawn on the server) and check the
  toast text.
- Only the transient toast; no death screen, no corpse, no respawn countdown (death is instant).
- The toast shares the discovery toast widget: a discovery toast showing at the same moment would
  be replaced by the respawn toast.
- No automation test covers it.
- The harness run of this round was polluted by the concurrent terrain WIP (pawns fell through the world); the respawn toast itself was not exercised by it.

## Follow-up (13:36) - harness re-run on the rebuilt exe

The other agent rebuilt the Game target at 12:57:57 with their terrain update (SM_BasinTerrain /`LandingBasin` map, `LFBlockoutGenerator.cpp`). A 2-client harness run on that exe (`.git/harness_r129.md`) is still **17 PASS / 10 FAIL**: same `RPC PROBE FAILED - probe armed but no harvest arrived` first failure, same chain; server log `ServerInteract: pawn ... at V(..., Z=-2033.74) resolved target 'none'` (pawn Z oscillating around the ground: -99, -2033, -552, +53) - the terrain collision is still not working. The other agent recorded the same result in their T-189 run-4 commit (`181e32b`: exe 12:57:57 still 17/27, pawn Z -2190.15, terrain collision still blocked). T-187's harness verification stays owed until the world collision works; nothing in this run is attributable to the respawn toast.

## Follow-up (14:25) - harness gate cleared after the terrain fix

The terrain collision work was fixed and committed by the other agent (T-195, `e9d051d`: authored `SM_BasinTerrain` heightfield + hidden spawn pad under the landing site that holds the pawn while the terrain collision bulk data streams in on a cooked build). On that world:

- **My 2-client harness run** (`.git/harness_r130.md`, 2026-12-30 13:58:16, 2 clients, 100 s, exe 13:44:04, cooked build containing the terrain WIP): **27 PASS / 0 FAIL**. Authority 19/0; client->server RPC probe PASS (client-originated `ServerInteract` produced an authoritative harvest); demolish RPC PASS; in-game trade + all three trade wire probes PASS; chat + private-message wire probes PASS; sprint PASS; every panel/settings/HUD-scale probe PASS; world event announcement PASS. Server log: `LF ServerInteract: pawn 'LivingFrontierCharacter_2147482082' at V(X=-8991.74, Y=-5392.00, Z=98.15) resolved target 'LFResource...'` (the pawn is grounded at the probe node now, instead of Z -1560 / -2033), and **0** `Fatal error` / `Ensure condition`.
- **The other agent's T-194** records 27/27 on the spawn-pad exe 13:59:24 as well (their run, `Documentation/AUDITS/`).
- This clears T-187's harness gate: the change is in the passing exe and the full 2-client flow passes with it.

Still not verified: the respawn toast text itself has no log line and was **not observed on screen or in a client log**. The server-side respawn path runs (authority check 14: "respawned 180 cm from the Aether Beacon"), and the replicated `RespawnCount` path is what the HUD tick reads, but "toast shown" remains compile/review evidence only. Limits above still stand.

## Follow-up (16:12) - runtime verified in a rendered session (T-205)

The toast path is now verified at runtime in a rendered session. A one-time `LF HUD: first
tick with character ... (respawn count 0)` diagnostic showed that the HUD `NativeTick` runs
with a real renderer and starts at count 0, and the server authority check 14 dying/respawn
at the Aether Beacon was followed on the very next tick by `LF HUD: respawn toast shown
(Aether Beacon)` in `.git/render_tick_204b.log` (0 fatal/ensure). Under the `-nullrhi`
2-client harness (`harness_r132.md`, exe 16:05:57, 27/27) no `first tick` line appears at
all: the headless harness does not tick UMG widgets, which is why T-201's toast log was
absent there. Limits: verified via the log line from `ShowRespawnToast(true)` on the host's
HUD, not by reading screen pixels; 4 s duration and discovery-toast overlap not visually
tested; remote-client HUD in a rendered session not run. See
`2026-12-30-respawn-toast-rendered-verified.md`.
