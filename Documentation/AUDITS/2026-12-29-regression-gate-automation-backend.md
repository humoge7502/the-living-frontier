# Regression gate on exe 22:43:59 - Unreal automation and backend suites (T-165)

Date: 2026-12-29
Build: Win64 Development `LivingFrontier.exe` 22:43:59 (HEAD at gate time `f031454`, T-164 HUD compass bearings; no code change in this round).

## Unreal automation

Command (run from the repo root, exit code 0):

```
LivingFrontier.exe Game\LivingFrontier.uproject -ExecCmds="Automation RunTests LivingFrontier; Quit" -unattended -nullrhi -nosplash -nopause -log -abslog=.git\automation_t165.log
```

Result: **10 test(s) total, 10 Success, 0 failed**, `**** TEST COMPLETE. EXIT CODE: 0 ****`, including `LivingFrontier.Missions.ChainContract` Success for the seven-mission chain. The raw automation log is under `.git/automation_t165.log` (not committed, like the earlier `.git/automation_*.log` runs).

## Backend

Command: `node Tests/run_backend_suites.mjs` (exit code 0)

```
PASS  Integration/nakama_persistence_smoke.mjs
PASS  Integration/nakama_economy_smoke.mjs
PASS  Integration/nakama_trade_smoke.mjs
PASS  Integration/nakama_characters_smoke.mjs
PASS  Integration/nakama_missions_smoke.mjs
PASS  Security/nakama_authorization_probe.mjs
TOTAL: 6 suite(s) passed, 0 failed
```

## Scope / honest limits

- No code changed in this round; this is a regression gate after T-160..T-164.
- This gate did not re-run the 2-client harness (last passed on this same exe, T-164: 26/26, authority 19/0, discovery A-G 7/0), the 5-/10-client scaling runs (last passed on exe 21:12:43, T-161), 15/25-client (KI-004 on the 24 GB machine) or the dedicated-server target (KI-007).