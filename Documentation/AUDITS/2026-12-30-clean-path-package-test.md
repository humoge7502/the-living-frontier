# 2026-12-30 - Clean-path packaged test: the package runs from a directory outside the repo (T-202)

## Why

The Gate G item "installs, launches, plays" and its known limit "no clean-machine install
test" had one gap that can be closed on this machine: the packaged build (T-199: exe
13:59:24, pak 14:36:34) had only ever been run in place from `Dist\Windows` inside the
repository. This checks that the packaged output is self-contained - it does not depend on the
repo directory, its files, or its paths - by copying the package to a fresh directory outside
the repo and running the packaged self-check and account workflow from there.

## What was done

- Copied the whole package `Dist\Windows` (0.82 GB) with `robocopy /E` to
  `C:\Users\shubh\lf_clean_test_131` (outside the repo). Copies were byte-identical: the
  packaged exe SHA-256 is `74DD7C86F3E4E5243936CAC8E687D9484F82E08462C69DFEA934A709DC818CF0`
  in both places (same hash the other agent recorded in T-199 supplement / T-200).
- Ran the packaged headless self-check from the copy:
  `C:\Users\shubh\lf_clean_test_131\LivingFrontier\Binaries\Win64\LivingFrontier.exe
  /Game/Maps/LandingBasin -nullrhi -unattended -nosplash -nosound -nop4 -lfautotest -log
  -abslog=C:\Users\shubh\lf_clean_test_131\headless_clean.log`, waited for
  `discovery self-check complete`, then terminated it.
- Ran the packaged account E2E from the copy with a fresh account:
  `... LivingFrontier.exe LandingBasin -lfaccounttest=clean131-b2d6ef504c@livingfrontier.local:<pw>
  -nullrhi -unattended -nosound -windowed -ResX=640 -ResY=480 -log
  -abslog=C:\Users\shubh\lf_clean_test_131\account_clean.log`; it self-exited.

## Results (executed 2026-12-30 local; log times UTC)

### Headless self-check from the out-of-repo copy (`headless_clean.log`)

- `LFAutoTest SERVER: authority self-check complete - 18 passed, 0 failed.` then
  `... - 19 passed, 0 failed.`
- `build self-check complete - 4 passed, 0 failed (world save seq 2413).`
- `demolish self-check complete - 3 passed, 0 failed.`
- `discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s)).` (single
  player: D..G skip as before)
- **0** `Fatal error` / `Ensure condition`; **0** lines in the log contain the repo path
  `C:\Users\shubh\game`.
- The copied package created/wrote its own `LivingFrontier\Saved\` state on the first run.

### Account E2E from the out-of-repo copy (`account_clean.log`)

- Fresh email `clean131-b2d6ef504c@livingfrontier.local`: `PASS sign-in`, `PASS character
  list`, `PASS create character` (new character `char_a85b7a833421`), `PASS persistence ready
  ..., status 'loaded seq 1'`, `PASS account save landed - stored seq 2, status 'saved seq 2'`,
  `LF AccountTest: RESULT PASS (character char_a85b7a833421).`, exit code 0.
- **0** lines with the repo path in the account log.

## Limits / notes

- Same machine, same Windows user profile/toolchain, same local Nakama backend as the
  in-place package test; this is a **path-independence / fresh-directory copy test**, not a
  clean-machine or clean-OS install test, and there is still no installer. The copy also
  carried the package's `Saved\` folder (config, logs, screenshots); only the account/world
  state came from a fresh run/test account.
- The clean-copy headless run is the earlier packaged exe 13:59:24 (same SHA-256 as T-199's
  and T-200's packaged harness runs); the other agent's later WIP (second art fixes,
  LFVisualCapture changes) is not in this package.
- Both runs were `-nullrhi`; audio not listened to, visuals not inspected in this test (the
  packaged visual QA was run in place in T-199).
- Copy directory `C:\Users\shubh\lf_clean_test_131` (0.82 GB) is left in place as evidence;
  it can be deleted safely.

## Evidence

- Logs: `C:\Users\shubh\lf_clean_test_131\headless_clean.log`,
  `C:\Users\shubh\lf_clean_test_131\account_clean.log`.
- Copy SHA-256 match: exe `74DD7C86F3E4E5243936CAC8E687D9484F82E08462C69DFEA934A709DC818CF0`
  (both copy and `Dist\Windows`).
