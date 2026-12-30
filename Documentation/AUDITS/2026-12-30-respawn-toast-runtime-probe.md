# 2026-12-30 - Respawn-toast runtime probe: log line added, still not observed in headless harness (T-201)

## Why

T-187 added a HUD "RESPAWNED at ..." toast that fires when the replicated `RespawnCount`
rises, but it had only been compile-checked/reviewed; the toast text had never been observed.
The T-197 follow-up cleared the harness gate, but the toast itself stayed unobserved. This
attempt adds a diagnostic log line to `ShowRespawnToast` so a 2-client harness run could
prove the HUD path is reached.

## What changed

- `Game/Source/LFGameplay/Private/LFGameHUDWidget.cpp`: `#include "LFGameplay.h"` and, at the
  end of `ShowRespawnToast`, `UE_LOG(LogLFGameplay, Log, TEXT("LF HUD: respawn toast shown
  (%s)"), bAtBeacon ? TEXT("Aether Beacon") : TEXT("basin landing site"));`. No behaviour
  change.

## Verification (executed 2026-12-30)

- **Build**: `build.ps1 -Target Both` -> Editor **OK** (191.27 s), Game **OK** (64.42 s), new
  exe **15:00:47**, exit 0.
- **2-client harness** (`.git/harness_r131.md`, exe 15:00:47, 2 clients, 100 s): **27 PASS /
  0 FAIL** (authority 19/0; RPC probe, demolish, trade + wires, chat + private-message wire,
  sprint, all panel probes, world event PASS). The first attempts of this round failed to
  start the server: the other agent's in-progress harness options made `"$MapPath?Listen"`
  expand to an empty variable name (`$MapPath?Listen`), so the map argument and `?Listen` were
  dropped and port 7777 never bound ("Server did not bind port 7777 within 180s"). Fixing the
  expansion to `${MapPath}?Listen` (line 100) made the server bind; the other agent recorded
  the same fix in their T-200 packaged-harness notes.
- **Toast log check** on that passing run: `LF HUD: respawn toast shown` appears **0 times**
  in the server log and 0 times in `client1.log` / `client2.log`, even though the server log
  shows `LF LivingFrontierCharacter_2147482358 died at V(X=5000.00, Y=5000.00, Z=400.00) and
  respawned at its Aether Beacon ...` and `authority check 14 pass - respawned 180 cm from
  the Aether Beacon ...` during the session (the host PC `LFPlayerController_2147482367`
  spawned at 09:48:12 and the respawn is at 09:48:20, so a HUD tick between them would have
  observed the rise).
- Conclusion: the toast is still **not observed**. Under `-nullrhi` the UMG widget tick is
  evidently not driving `ShowRespawnToast` in the harness session (or the host's widget is
  not ticking), so the headless harness cannot prove the on-screen toast. The diagnostic log
  line is kept for a future real-renderer session; no claim of runtime toast behaviour is
  made.

## Limits

- The toast has never been seen on screen. `ShowRespawnToast` was not called in the harness
  run (no log line) despite `DieAndRespawn` running on the host; this is a limitation of the
  headless harness evidence, not proof about a rendered client.
- The harness script's `ExePath`/`CookedLogsPath`/`MapPath` options are the other agent's
  uncommitted WIP (T-200); this round only fixed the `$MapPath?Listen` expansion.
