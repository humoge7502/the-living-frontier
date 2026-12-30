# 15-client scaling revalidation on exe 03:12:50 - NOT cleared (T-177)

Date: 2026-12-30
Build: Win64 Development `LivingFrontier.exe` 03:12:50 (includes T-175 and the other agent's committed T-176 in the tree at run time).

## Run 1 - valid partial evidence, trade gate failed

Raw report: `2026-12-30-scaling-15client-exe0312.md`

- 15 of 15 clients joined; `Join succeeded` appeared 15 times; 15/15 clients were welcomed after 63 s of startup wait.
- All 15 clients replicated the server: ticks **323-338**.
- Server authority checks: **19 passed / 0 failed**. Client inventory writes refused: **15 of 15**.
- Discovery self-check: **A-G 7/0**.
- **In-game trade FAILED**: server log `TRADE CHECK FAILED - need two connected players with ready, saved persistence (found 0)` at 04:33:51Z. The In-game trade gate and six chained gates (trade RPC, accept, cancel, chat RPC, chat validation, sprint) did not pass: 19/26 gates passed.
- The likely cause is `ArmTradeSelfCheck`'s 20 x 1 s retry window expiring before two clients had ready, stored persistence after the slow 15-client startup. This is a harness timing limitation, not evidence of a game defect; it was not confirmed by a rerun.

## Run 2 - invalid, external interference

Raw report: `2026-12-30-scaling-15client-exe0312-2.md`

- The harness console reported 15/15 clients welcomed after 87 s, then its report showed **0 Join succeeded** and all 26 gates failed.
- `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs` (including the server log) did not exist by the time the report was read; the directory was also missing afterwards.
- This is consistent with a concurrent cook/packaging by the other agent removing the Saved tree mid-run. The result is invalid and is not a game or scaling result.

## Current verified scaling baseline

- **5-client 100 s** and **10-client 100 s**: 26/26 gates, authority 19/0, discovery A-G 7/0 on exe 02:08:03 (T-173). Those remain the latest verified scaling runs.
- Prior **15-client pass**: exe 07:44:02 (T-125), 26/26. It has not been revalidated on exe 03:12:50.
- **25-client**: still not reached (KI-004, 24 GB machine). Dedicated-server target blocked (KI-007).
- Test-harness limitation recorded as KI-042 (open).

Next action: rerun 15-client when the machine is idle and no cook/packaging is running; consider extending `ArmTradeSelfCheck`'s ready-player wait for large client counts before counting 15-client as verified on the current exe.