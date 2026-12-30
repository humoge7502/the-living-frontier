# 2026-12-31 - Packaged candidate refreshed on exe 02:22:39 (probe-timing fix T-238, 29-gate harness): packaged harness 29/29 in the retry (T-239)

## Why

The T-238 package (exe 01:51:40, pak 02:06:07) was built with the T-235/T-237 verification
additions (remote guild + market probes) but had failed the guild gate once in its packaged run
(28 PASS / 1 FAIL - the guild leave round trip took 3.0 s vs a 2.5 s probe window, T-238).
The probe-timing fix (T-238, `76c7b9b`, dev exe 02:22:39) needed a package to verify on.

## What was done

1. Previous package kept as `Dist\Windows_2026-12-31_0232_prev` (that is the exe 01:51:40
   package from earlier in round 144; its packaged run was 28/29 due to the guild leave
   window, and its retry hit a backend socket blip - see T-238).
2. `Tools/build-tools/package_windows.ps1`: `BUILD SUCCESSFUL`, exit 0. Packaged exe
   **02:22:39**, pak **02:35:50**. Exe SHA-256
   `A94B1DBCD5C23767AD3A69555BD289A902FB4C15966C422211CBBB7937E533F5` = dev exe (byte
   identical). 13 audio assets re-cooked (~02:35:35).

## Verification on the refreshed package (executed 2026-12-31 local; log times UTC)

### 1. Headless self-check (`.git/pkg238b_headless.log`, `-lfautotest -nullrhi`)

- authority **18/0** then **19/0**; build **4/0** (world save seq 2650); demolish **3/0**;
  discovery **3/0** (journal 1 site); Aether Bloom began; First Light + Foothold completed;
  **0** fatal/ensure.

### 2. Packaged 2-client harness (29 gate rows)

- **First attempt** (`.git/harness_pkg238b.md`, 02:42:54): **19 PASS / 10 FAIL** - a transient
  dev-backend socket blip during the run: server log `21.11.13.355 Nakama auth failed: socket
  error:` for both client characters (`char_Krishna-539B4DCB46E5`, `char_Krishna-AC8EA34C4171`),
  `Persistence auth failed ... retry 1/6 in 2 s` then `retry 2/6`, and `Persistence ready ...
  (new character)` at 21.11.58/59 (recovered by the T-216 retry code); the trade check then
  failed `Offer failed: could not reach the backend` (21.12.14) and the chained gates +
  guild/market probes failed. The Nakama container reported running/healthy, 0 restarts, and
  `/healthcheck` 200 immediately after. This is the recurring dev-backend `socket error`
  transient (cf. KI-047), not the probe timing.
- **Retry** (`.git/harness_pkg238c.md`, 02:50:38): **29 PASS / 0 FAIL** - 2/2 joined;
  authority 19/0; in-game trade PASS; trade wire probes PASS; chat + private-message wire PASS;
  sprint PASS; all panel probes PASS; world-event chat PASS; **Guild panel create/leave round
  trip PASS** (guild probe PASS - create + leave round trip on the remote clients);
  **Market panel read round trip PASS** (market probe PASS - opened (P) + browse read round
  trip on the remote clients); **0** fatal/ensure in server + both client logs. Host
  `Persistence ready for char_Krishna-81EB8CE19089 (loaded seq 750)`, then clients
  `Krishna-2C1214EA477F` and `Krishna-077052A640F7` ready. No auth-failure lines this run.
- So the guild/market gate verification (29 gate rows) and the T-238 timing fix are verified
  on the packaged exe 02:22:39.

## Limits / notes

- The 19/29 first attempt is recorded, not hidden: it is a backend socket transient; the
  retry passed 29/29 with no code change between them. The 5 s guild leave budget was verified
  in this run (both clients PASS) but the budget is a judgement call.
- The harness script has **29** gate rows (27 original + Guild panel create/leave round trip +
  Market panel read round trip); the other agent's T-235/T-237 messages say "gate (28)" and
  "gate 30".
- Account E2E and `-lfvisualqa` (19 shots) were not re-run on this package (they were on the
  previous exe 01:51:40 package: account RESULT PASS, 19 shots; this package differs only by
  the probe-timing change in `LFAutoTestReporter.cpp`). Not asserted for the new package.
- Rendered harness/perf (T-229) and clean-path test (T-231) were measured on exe 23:01:23,
  not re-run here. No installer/clean-OS test; audio not listened.

## T-240 follow-up:

Account E2E was re-run on this package: fresh `pkg239-de2ab147f5@...` -> `char_f7e54ad6d844`, seq 1->2, RESULT PASS (`.git/pkg239_account.log`); `-lfvisualqa` exit 0, 19 shots (`.git/pkg239_visualqa.log`), non-degenerate stats. See `2026-12-31-package-t239-account-visual.md`.
