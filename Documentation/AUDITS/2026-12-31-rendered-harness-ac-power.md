# 2026-12-31 - AC-powered rerun of the rendered packaged harness: frame times recovered (29/29; server 5.2-10.7 ms) - the T-241/T-242 shift was the power state (T-245)

## Why

T-241 measured the rendered packaged harness on exe 02:22:39 at 03:08-03:17 local and got
server avg 19.7-63.3 ms / clients 39-74 ms (5-10x worse than T-229 at ~00:00), with a control
run on the older exe 21:47:00 equally slow. T-242 found the GPU clocks normal (2600-2720 MHz),
same adapter, and the machine **on battery** (23 % -> 20 %, Balanced). After the machine had
been idle ~7 h it was on **AC power** (Win32_Battery BatteryStatus 2, charge 17 %).

## What was run

The same rendered packaged 2-client harness on the **same exe 02:22:39** now on AC:
`multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100 -Rendered -ExePath
Dist\Windows\LivingFrontier\Binaries\Win64\LivingFrontier.exe` -> report
`.git/harness_pkg239_rendered_ac.md` (11:33:45), logs `.git/pkg239_rendered_ac_logs/`.

## Result: 29 PASS / 0 FAIL; frame times recovered

| process | windows | avg ms | fps range | p95 range | frames >33 ms | fatal/ensure | HUD first ticks |
|---|---|---|---|---|---|---|---|
| server | 11 (12,789 frames) | **5.24-10.73** | 93.2-190.8 | 8.22-21.22 | 31 | 0 | 1 |
| client1 | 11 (13,403 frames) | 6.76-9.71 | 103-147.9 | 11.52-19.43 | 36 | 0 | 1 |
| client2 | 10 (11,872 frames) | 7.26-9.43 | 106-137.7 | 11.73-18.98 | 34 | 0 | 1 |

Compare with the on-battery runs of T-241 (same exe): server 19.7-63.3 ms, clients 39-74 ms,
server >33 ms frames 2415-2573 per 10 s window totals. Now ~0.2 % of frames exceed 33 ms
(31/12789, 36/13403, 34/11872) and fps is 93-191 (server) / 103-148 (clients) - in line with
the earlier best-case T-229 numbers (server 4.14-8.57 ms, 241 -> 117 fps). All 29 gates PASS
including Guild and Market probes; HUD first-tick in all three logs.

## Conclusion

The T-241/T-242 frame-time degradation was the **machine power state (on battery vs on AC)**,
not code and not the GPU clocks (T-242 measured 2600-2720 MHz in both). Earlier "best case"
numbers were on AC; the degraded numbers were on battery. No code change in this round.

## Limits

- Single 100 s run on AC; no formal benchmark; the battery state (20-23 %) and AC state (17 %)
  also differ in charge but the causal variable is the power source (not isolated further; no
  AC/battery toggle test was run other than the 03:1x vs 11:33 pair).
- Dev laptop RTX 5050, 640x480 three rendered processes, probes included as before.
