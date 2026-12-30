# 2026-12-30 - Respawn toast runtime-verified in a rendered session; headless harness does not tick UMG (T-205)

## Why

T-187 added the HUD "RESPAWNED at ..." toast; T-201 added a `LF HUD: respawn toast shown`
log line to `ShowRespawnToast`, but the 2-client `-nullrhi` harness never logged it even
though the server's authority check 14 respawned the host pawn at its Aether Beacon. This
round established whether the toast works at runtime and why the harness could not see it.

## What was done

- Added a one-time diagnostic in `ULFGameHUDWidget::NativeTick` (after the `Character` null
  check): `LF HUD: first tick with character %s (respawn count %d)` - logs the first tick that
  sees a character and the replicated `RespawnCount` at that moment (diagnostic only).
- Built Game (Editor not needed): **OK, 52.42 s, exe 16:05:57**.
- Ran the 2-client harness on that exe (`.git/harness_r132.md`): **27 PASS / 0 FAIL** - but
  **no** `LF HUD: first tick` line in the server log or either client log. So under
  `-nullrhi` the UMG widget tick is not driving `NativeTick` at all - that is why the toast
  line was absent in T-201, not a broken toast condition.
- Ran the dev exe with a **real renderer**: `"LandingBasin?Listen" -port=7777 -lfautotest
  -lfephemeralidentity -windowed -ResX=1280 -ResY=720 -nosound -unattended -nosplash -log
  -abslog=.git/render_tick_204b.log` (the local listen server has a real local player, so
  the authority self-check runs against its own HUD-owning pawn).

## Evidence (`render_tick_204b.log`, log times UTC)

- `[10.41.56:137] LF HUD: first tick with character LivingFrontierCharacter_2147482358
  (respawn count 0)` - the HUD tick **is** running in a rendered session, starting at count 0.
- `[10.42.04:142] LF LivingFrontierCharacter_2147482358 died at V(X=5000.00, Y=5000.00,
  Z=400.00) and respawned at its Aether Beacon ...`
  `[10.42.04:142] LFAutoTest SERVER: authority check 14 pass - respawned 180 cm from the
  Aether Beacon instead of the far death spot (health 1910).`
- `[10.42.04:145] LF HUD: respawn toast shown (Aether Beacon)` - the HUD's tick saw the
  replicated `RespawnCount` rise and called `ShowRespawnToast(true)`. **The respawn toast
  path is verified at runtime in a rendered session.**
- `0` `Fatal error` / `Ensure condition` lines in that run.
- A first rendered run (`.git/render_tick_204.log`) also logged the first tick at count 0;
  the wait loop stopped on that line before the self-check ran, so it is not used as toast
  evidence.

## Limits / notes

- Verified through the `ShowRespawnToast` log line (called with bAtBeacon=true on the host's
  HUD) - not by reading the toast's on-screen pixels; the widget/text is the same
  `DiscoveryToastText` used by the discovery toast. The 4 s display duration and overlap with
  a discovery toast were not visually tested.
- The rendered session is a **single-player listen server** (host's own local player); the
  remote-client HUD in a rendered two-client session was not run (the 2-client harness is
  `-nullrhi`, where UMG does not tick). Clients run the same widget/tick code.
- The two diagnostics (T-201 `respawn toast shown`, T-205 `first tick ...`) stay in the HUD
  code at Log level; they are one-shot/once-per-respawn.
