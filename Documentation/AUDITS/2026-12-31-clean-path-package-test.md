# 2026-12-31 - Clean-path test of the T-228 package (exe 23:01:23): runs from a directory outside the repo (T-231)

## Why

T-202 proved path independence for the old exe 13:59:24 package. The package has since been
rebuilt several times (now T-228, exe 23:01:23 / pak 23:39:31). This re-checks that the
current package is still self-contained by copying it outside the repository and running the
packaged self-check and account workflow from there.

## What was done

- Copied `Dist\Windows` (package T-228: exe 23:01:23, SHA-256
  `C07A6CBAAD340DDBD900AC58C74697271013FDB868BD32F5CF1CEA0A5340C0CB`, pak 23:39:31) with
  `robocopy /E` to `C:\Users\shubh\lf_clean_test_140` (outside the repo, 0.7 s).
  Copied exe hash equals `Dist\Windows` hash.
- Headless self-check from the copy (`...\LivingFrontier\Binaries\Win64\LivingFrontier.exe
  /Game/Maps/LandingBasin -nullrhi -unattended -nosplash -nosound -nop4 -lfautotest -log
  -abslog=C:\Users\shubh\lf_clean_test_140\headless_clean.log`), waited for
  `discovery self-check complete`, terminated.
- Account E2E from the copy: fresh `clean140-03d1ca56e8@livingfrontier.local`,
  `-lfaccounttest`, self-exited.

## Results (executed 2026-12-31 local; log times UTC)

### Headless from the out-of-repo copy (`headless_clean.log`)

- authority **18/0** then **19/0**; build **4/0** (world save seq 2589); demolish **3/0**;
  discovery **3/0** (journal 1 site; D..G single-player skip); Aether Bloom began;
  **0** `Fatal error` / `Ensure condition`; **0** lines with the repo path `C:\Users\shubh\game`.

### Account E2E from the copy (`account_clean.log`)

- `PASS sign-in`, `PASS character list`, `PASS create character` (`char_81a05bae2f39`),
  `PASS persistence ready ... 'loaded seq 1'`, `PASS account save landed ... seq 2`,
  **RESULT PASS**, exit 0; **0** lines with the repo path.

## Limits

- Same machine, same Windows user profile and the same local Nakama backend as the in-place
  package tests; a path-independence copy test, not a clean-OS/clean-machine install; no
  installer. The copy was made from `Dist\Windows` including its `Saved\` folder; account and
  world state came fresh from the test run.
- Headless `-nullrhi` only; audio not listened; no rendered run from the copy (rendered
  package harness T-229 ran in place).
- Copy directory `C:\Users\shubh\lf_clean_test_140` (0.82 GB) is left in place as evidence;
  safe to delete.

## Evidence

- `C:\Users\shubh\lf_clean_test_140\headless_clean.log`,
  `C:\Users\shubh\lf_clean_test_140\account_clean.log`.
