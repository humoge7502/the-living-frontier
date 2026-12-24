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
Never disable tests to go green; never hide warnings without documented justification.
