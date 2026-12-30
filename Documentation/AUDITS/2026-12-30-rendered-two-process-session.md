# 2026-12-30 - Rendered two-process session: remote client HUD ticks, replication and probes work with a real renderer (T-209)

## Why

T-205 verified the host's HUD tick and respawn toast in a rendered **single-process** listen
server; the 2-client harness runs `-nullrhi`, where UMG never ticks (no `first tick` log in
any of the three logs). So a **remote client's HUD with a real renderer** had never been
exercised. This runs the dev exe (16:05:57, built from the tree with the T-205 HUD
diagnostics) with rendering for both sides and checks the client's HUD tick, replication and
probes.

## What was run (dev exe 16:05:57, no -nullrhi)

- Server: `Game\Binaries\Win64\LivingFrontier.exe "LandingBasin?Listen" -port=7777
  -lfautotest -lfephemeralidentity -windowed -ResX=1280 -ResY=720 -nosound -unattended
  -nosplash -log -abslog=.git/render2p/server.log`
- Once the server log showed `IpNetDriver listening on port 7777`, client:
  `... LivingFrontier.exe 127.0.0.1:7777 -lfephemeralidentity -windowed -ResX=640 -ResY=480
  -nosound -unattended -nosplash -log -abslog=.git/render2p/client.log`
- Ran ~30 s of gameplay, then both processes were stopped. Manual orchestration, not a
  harness-gate run.

## Evidence

Server (`.git/render2p/server.log`, 1205 lines, **0** `Fatal error` / `Ensure condition`):

- `11.07.13:297 LF pawn spawn: 'LivingFrontierCharacter_2147482358' ... (authority=1, local=1)`
  then `11.07.13:477 LF HUD: first tick with character LivingFrontierCharacter_2147482358
  (respawn count 0)`.
- `11.07.21:479 LF HUD: respawn toast shown (Aether Beacon)` (after authority check 14).
- `11.07.23:422 LogNet: Join succeeded: Krishna-8D5CB8A44270`.
- `11.07:35:499 authority self-check complete - 18 passed, 0 failed` then `... - 19 passed,
  0 failed`; `build self-check complete - 4 passed, 0 failed (world save ...)`;
  `demolish self-check complete - 3 passed, 0 failed` (11:07:40).

Client (`.git/render2p/client.log`, 1061 lines, **0** fatal/ensure, **0** lines matching probe
`FAILED`):

- `11.07.24:086 LF pawn spawn: 'LivingFrontierCharacter_2147482361' ... (authority=0, local=1)`.
- `11.07.24:159 LF HUD: first tick with character LivingFrontierCharacter_2147482361
  (respawn count 0)` - **the remote client's HUD `NativeTick` runs with a real renderer**.
- `replicated server tick 11, harvests 1, authority checks 18 pass / 0 fail, rpc probe 0 pass
  / 0 fail ...`; by tick 30-31: `authority checks 19 pass / 0 fail, rpc probe 1 pass / 0 fail`
  - server tick replication, authority 19/0 and the client-originated RPC probe result are
  visible on the rendered client.
- 13 `probe PASS` lines: settings (Escape open/close, quality preset), main menu, inventory,
  map, crafting, social panel open/close. The client probe sequence had only reached about
  server tick 31 when both processes were stopped.

## Limits

- **Not the full 27-gate harness**: the run was stopped at ~server tick 31 (probe suite not
  exhausted; trade/chat/private-message wire probes were not reached in this window). The
  full suites are verified by the headless 2-client harness (`harness_r132.md` 27/27, exe
  16:05:57) and the packaged run (T-200).
- One remote client only (not two), windowed 1280x720 server + 640x480 client on the
  RTX 5050 dev laptop; no frame-rate measurement, no visual inspection of the window.
- Both processes were stopped manually after the checks; no crash/ensure occurred up to
  then.
