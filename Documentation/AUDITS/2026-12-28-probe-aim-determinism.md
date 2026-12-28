# 2026-12-28 - Deterministic harvest-probe aim (replicated target) and -lfquitafter in any session

## 1. Harvest probe: why shot 1 could still miss

The earlier fix (`2c1e350`) aimed from the eye point instead of the feet, which stopped the ray
passing 64 cm above the node. The remaining intermittent failure was the **server-only** aim:
`KeepProbeAimed` calls `SetControlRotation` on the server's copy of the remote client's
controller, but the client's own movement updates (`ServerMove`) carry the client's view rotation
and overwrite it. When a move was processed just before `ServerInteract`, the server re-traced
along the client's real (un-aimed) view and logged `resolved target 'none'` for the first shot
(observed: shot 1 none at 07:18:13.801, shot 2 hit at 07:18:15.280 in the previous round).

## 2. Fix (`bce1fcb`)

- `ALFAutoTestReporter` now has a replicated `FVector RpcProbeAimPoint` (registered in
  `GetLifetimeReplicatedProps` immediately before `bRpcProbeActive` so the point arrives with,
  or before, the flag). `ArmRpcProbe` sets it to the chosen node's location.
- In the client branch of `ALFAutoTestReporter::Tick`, while `bRpcProbeActive && !bRpcProbeFired`
  the client aims **its own** controller and pawn at `RpcProbeAimPoint` from its eye point every
  tick (`GetActorEyesViewPoint` -> `(RpcProbeAimPoint - Eye).Rotation()`). The view rotation the
  client sends in its next `ServerMove` is therefore the aimed one, and the server's
  `TraceInteractTarget` (which uses the controller's view rotation) traces at the node even when
  a move arrives between `KeepProbeAimed` and `ServerInteract`.
- The server's `KeepProbeAimed` (now eye-based) stays as-is; it still covers the host/local case.

## 3. -lfquitafter now works outside -lfautotest

`-lfquitafter=<seconds>` was set up at the end of `ALivingFrontierGameMode::BeginPlay`, after the
`if (!FParse::Param("lfautotest")) { ... return; }` block, so a normal standalone, listen or
`-lfvisualqa` session could never use it (the menu smoke in round 78 waited 60 s and was killed by
hand; the hook only worked under the harness). The block was moved to just before that early
return (after the world-event director spawn) in the same commit.

## 4. Verification

- Editor target `LivingFrontierEditor Win64 Development`: **Result: Succeeded** (26.84 s).
- Game target `LivingFrontier Win64 Development`: up to date, exe timestamp 13:15:39 postdates
  the source edits (13:14:44); a full editor+game build was exercised for this change.
- `-lfquitafter=9` on a **normal standalone** launch (no `-lfautotest`), log
  `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs/quit_hook_smoke.log`:

  ```
  LF MainMenu: constructed (account/pilot + Host / Join / Offline / Quit)
  LF MainMenu: open
  LF test hook: graceful exit requested by -lfquitafter.
  ```

  the process exited by itself with exit code 0 at ~5.5 s after the menu opened (9 s after begin),
  instead of having to be killed.
- Two-client harness, 100 s (`.git/harness_r80.md`): **23/23 gates PASS** - 2/2 clients joined,
  replication tick 122/122, authority checks 9 passed / 0 failed, 2/2 refused inventory writes,
  harvest RPC probe PASS, demolish probe PASS, trade offer/accept/reload + wire probes PASS, chat,
  chat refusals, sprint, settings, menu, inventory, map, social, character sheet, settlement
  panel and crafting probes PASS.
- Harvest probe log (`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs/LivingFrontier.log`):

  ```
  RPC probe armed for pawn 'LivingFrontierCharacter_2147482103' aimed at node at V(X=-9161.74, Y=-5392.00, Z=130.00) (baseline harvests 1)
  LF ServerInteract: pawn 'LivingFrontierCharacter_2147482103' at V(X=-8991.74, Y=-5392.00, Z=98.15) resolved target 'LFResourceNode_2147482194' (LFResourceNode)
  RPC probe PASS - a client-originated ServerInteract produced an authoritative harvest (1 -> 2).
  ```

  The probe's **first** shot (1.25 s after arming) hit the node; unlike the previous round there was
  no `'none'` from the probe pawn. The one `resolved target 'none'` in the log belongs to the host
  pawn (`...2025`) at its spawn point (`X=-124.40, Y=-70.34`) - an ordinary interact with nothing in
  range, not the probe.

## 5. Limits

- Verified on one harness run for this commit (the prior round's harness runs plus this one make
  four consecutive green harvest gates since the eye-aim fix; the first-shot miss was only seen
  before this replicated-aim change).
- The client-side aim exists only in the test reporter (`-lfautotest`); the shipping game's
  interaction uses the player's own camera, unchanged.
- `RpcProbeAimPoint` is a replicated Vector on the reporter; it is test-only and has no effect when
  the reporter is not spawned (no `-lfautotest`).
