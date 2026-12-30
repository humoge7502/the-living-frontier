# TESTING / QA — THE LIVING FRONTIER

Rule: nothing is "done" because code was written. Compile + relevant tests + evidence, or it isn't done.

## Layers
1. Code: C++ compile, clang-format/clang-tidy, dependency checks.
2. Unreal: Blueprint compile, asset integrity, map load, material/shader checks, Automation Framework.
3. Gameplay: movement/interaction, inventory/crafting, missions, NPC, save/load.
4. Multiplayer: multi-client + dedicated server, latency/packet-loss sim, reconnect, race conditions, authority checks.
5. Performance: CPU/GPU frame times (percentiles!), RAM/VRAM, bandwidth, load times, tick stability.
6. Security: authn/z, input validation, economy-exploit tests, rate limits, secret scan.
7. Release: clean package/install/update/rollback, crash reporting, platform compat.

## Tooling targets
Unreal Automation Framework · Gauntlet · Unreal Insights · GoogleTest · Playwright (web/admin) ·
k6 (HTTP load) · Prometheus+Grafana · OWASP ZAP (web).

## Quality gates (initial targets)
Unit pass 100% · 0 critical security vulns · 0 critical gameplay defects · 0 persistent-data loss ·
0 dedicated-server crashes in soak test · 60 FPS on defined reference hardware (frame-percentile based).

## Soak testing (long-duration)

`Tools/build-tools/soak_test.ps1` runs a listen server + N clients for `-Minutes`, sampling
working set / private bytes / server log size every `-SampleSeconds`, and reports database size
and row-count deltas from the local compose stack. It counts fatal errors and ensures, aborts if
a process exits, and writes `Documentation/AUDITS/<date>-soak-<minutes>m.md` + `.csv`.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\build-tools\soak_test.ps1 -Minutes 5 -ClientCount 2 -SampleSeconds 30
```

It stops every `LivingFrontier` process at start and at the end, so do not run it while another
harness/build is active. It is a stability/memory measurement, not a gameplay gate. First result
(2026-12-28, 5 min, 2 clients): PASS, 0 fatals/ensures, +27.5 MB working set over 292 s, DB +0.01 MB
- see `Documentation/AUDITS/2026-12-28-soak-test.md`. Limits: headless (`-nullrhi`), short
window, no network/GPU metrics.
Never disable tests to go green; never hide warnings without documented justification.

## Unreal automation tests

Three Nakama contract tests, six chat tests, two client-settings tests, one mission-chain contract test and one UI toast formatter test run in the Unreal Automation Framework under the group `LivingFrontier` (`LivingFrontier.Networking.*`, `LivingFrontier.Chat.*`, `LivingFrontier.Client.*`, `LivingFrontier.Missions.*`, `LivingFrontier.UI.*`). Run them headless with the editor commandlet:

```powershell
& 'C:\Users\shubh\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'C:\Users\shubh\game\Game\LivingFrontier.uproject' -ExecCmds="Automation RunTests LivingFrontier; Quit" -unattended -nullrhi -nosplash -nopause -log -abslog=C:\Users\shubh\game\.git\automation.log
```

Look for `Test Completed. Result={Success}` lines. 2026-12-30: **13/13 pass** on exe 13:59:24 (re-run 14:31; also 13/13 on exe 13:44:04) (3 Networking + 6 Chat (including TellCommand and ReplyCommand private-message parsing/formatting) + 2 Client (look-sensitivity, panel key bindings) + 1 Missions chain-contract + 1 UI (PrivateMessageToast formatter)). The tests cover pure serialisation/verdict parsing, the client-local chat mute parser + transcript filter + mute-list serialisation + /who + /tell and /reply parsing/formatting, the look-sensitivity clamping/multiplier/label/persistence helpers, the panel-shortcut key validation/duplicate/persistence helpers and the private-message HUD toast formatter; they do not run a game session.

