# 2026-12-28 — Backend regression run after the world RPC access-control change (KI-032)

At `236c01b` (after the other agent's input-key-dispatch / probe work landed), the whole backend
suite was re-run against the local Docker stack (Nakama 3.24.0 + Postgres 16):

| Suite | Result |
|---|---|
| `Tests/Integration/nakama_persistence_smoke.mjs` | **21 passed, 0 failed** |
| `Tests/Integration/nakama_economy_smoke.mjs` | **18 passed, 0 failed** |
| `Tests/Integration/nakama_trade_smoke.mjs` | **43 passed, 0 failed** |
| `Tests/Integration/nakama_world_smoke.mjs` | **25 passed, 0 failed** |
| `Tests/Security/nakama_authorization_probe.mjs` | **8 passed, 0 failed** |

World-suite side effect handled: the suite writes the world document (it is the world-server account
now), so the document was backed up from Postgres before the run and restored through
`lf_save_world` afterwards — final `lf_world` state seq 1412, 8 structures, 6 settlements (same
content as before). This also re-confirms that the game server's account still has world access
after the KI-032 restriction.

First run of the authorization probe in this round: 8/8 PASS (same as when introduced).

Not re-run here: the 100-user load probe (last result in `2026-12-28-backend-load-probe.md`), and
the Unreal harness (previous evidence: 17/17 PASS in `2026-12-28-worldacl-harness2-2client.md`).
