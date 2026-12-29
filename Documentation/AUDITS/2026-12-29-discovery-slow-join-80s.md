# Discovery self-check survives a 50 s delayed client join (KI-039) (T-150)

Date: 2026-12-29
Build: Win64 Development `LivingFrontier.exe` 13:22:40.
Method: manual listen server started with `-lfautotest -lfephemeralidentity -nullrhi`; waited for the net driver to bind, then waited 50 s before launching client 1, and 4 s more before client 2. The session then ran 70 s. This is not the 26-gate harness; it checks the discovery self-check under a deliberately slow join.

Observed server log (local time = UTC + 5:30; server bound at 13:26:53, clients started at 13:27:47 and 13:27:51):
- `[2026.12.29-07.57.53:095] LFAutoTest SERVER: discovery self-check using uncharted site 'Site_Basin_Anomaly' (journal starts at 0).`
- `discovery check A pass - out-of-range scan refused.`
- `discovery check B pass - in-range scan recorded 'Site_Basin_Anomaly', journal 0 -> 1, credits 5 -> 45.`
- `discovery check C pass - repeat scan of a charted site paid nothing.`
- `discovery check D pass - second character charted the already-known site 'Site_Basin_Anomaly' (journal 0 -> 1, credits 0 -> 40).`
- `discovery self-check complete - 4 passed, 0 failed (journal now 1 site(s)).`

Result: **A-D 4/0** with clients 50 s late.

Pre-fix observation on exe 13:09:41 (only the first wait raised to 80 s; the second-fresh wait was still 20 s) with the same 50 s delayed-client setup: A-C passed, then `discovery check D skipped - no second connected character with an empty journal for site 'Site_Basin_Anomaly'` and `complete - 3 passed, 0 failed`. That is why the second-fresh wait was also raised to 40 x 2 s in this build.

The standard 2-client harness on the same final exe 13:22:40 passed **26/26 gates**, authority 19/0, with discovery A-D 4/0: `2026-12-29-discovery-80s-waits.md`.