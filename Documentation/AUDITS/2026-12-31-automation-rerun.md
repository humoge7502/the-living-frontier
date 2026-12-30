# 2026-12-31 - Unreal automation re-run on the current code (editor build 02:22:39): 15/15 Success (T-243)

## Why

The last automation run was `.git/automation_marketprobe.log` at 01:53 (15/15, exe 01:51:40).
The only code change since is T-238 (probe timing constants in `LFAutoTestReporter.cpp`, built
02:22:39). This re-run confirms the automation suite on the current code.

## Command and result

`UnrealEditor-Cmd.exe C:\Users\shubh\game\Game\LivingFrontier.uproject
"-ExecCmds=Automation RunTests LivingFrontier; Quit" -unattended -nullrhi -nosplash -nopause
-log -abslog=.git\automation_r147b.log`

- **Found 15 automation tests; 15 Success / 0 Fail; TEST COMPLETE EXIT CODE 0; 54.1 s.**
- Log `.git/automation_r147b.log`. The command line is logged with the quoted ExecCmds
  (`-ExecCmds="Automation RunTests LivingFrontier; Quit"`).

## Note: the first attempt was stuck

The first attempt used `Start-Process -ArgumentList ... '-ExecCmds=Automation RunTests
LivingFrontier; Quit' ...`, which dropped the quotes: the log showed
`-ExecCmds=Automation RunTests LivingFrontier; Quit -unattended ...`; it printed
"Ready to start automation" at 22:15:06 UTC and never "Found N automation tests" (~13 min).
The editor was killed and the suite re-run with the `&` call operator (quotes preserved) - 54 s,
15/15. Lesson: pass the ExecCmds argument quoted (call operator or embedded quotes).

## Limits

- The editor build (02:22:39) is the same source as the packaged exe 02:22:39; this is the
  dev editor automation, not a separate test on the packaged binary (the packaged harness
  T-239 29/29 + T-240 account/visual cover that).
- 15 tests only (the existing suite; no new automation tests this round).
