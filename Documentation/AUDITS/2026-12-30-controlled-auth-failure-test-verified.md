# 2026-12-30 - Controlled auth-failure retest on exe 20:51:57: retries 1/6..6/6 then recovery; harness 27/27 (KI-047 + KI-048 verified) (T-221)

## Setup

- Dev exe **20:51:57** (built by the other agent from the tree containing the committed T-216
  retry fix `585c9a7` and the committed T-219 KI-048 sequencing fix `de8ce6f`, plus their
  then-uncommitted guild-UI work).
- The server/client logs in `Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs` were deleted
  **before** the run (an earlier attempt had been a false start because the watcher matched the
  stale previous log and restarted Nakama too early).
- `docker stop livingfrontier-nakama-1` at 21:04:28 local; the 2-client harness was launched;
  the watcher polled the new server log for `Persistence auth failed` and then ran
  `docker start livingfrontier-nakama-1` (observed at 21:05:07).

## Result: real auth failure, retries, recovery

Server log (log times UTC; 15:34 UTC = 21:04 local):

- `15.34.52.710 Persistence auth failed for char_Krishna-81EB8CE19089 (no response from
  backend); retry 1/6 in 2 s.` then retry 2/6, 3/6, 4/6, 5/6 and
  `15.35.08.621 ... retry 6/6 in 2 s.` - the host was retrying for ~16 s while Nakama was down.
- `15.35.12.433 Persistence ready for char_Krishna-81EB8CE19089 (loaded seq 707)` - once Nakama
  was restarted the retry succeeded and the host loaded its character.
- Clients then ready: `15.35.50.774 char_Krishna-7523FC21481C (new character)` and
  `15.35.57.704 char_Krishna-2A2440F443CE (new character)`.
- Therefore the T-216 retry loop works across the full 6-attempt budget, not only the first
  retry (attempt 1 / T-219 showed retry 1/6 recovering in 1.9 s).

## KI-048 ordering fix verified

- `15.35.54.754 discovery self-check complete - 7 passed, 0 failed (journal now 1 site(s)).`
- `15.35.55.840 trade check armed - offerer 'LivingFrontierCharacter_2147482358' (1947 credits) ...`
- `15.35.58.778 trade check PASS - offer accepted and reloaded; offerer credits 1947 -> 1946 ...`
- After the fix the trade check waits for the discovery self-check to settle, so the discovery
  credit payout (+40) no longer lands inside the trade window. In the pre-fix controlled
  attempt (exe 19:53:34, T-219) discovery check B ran after the trade arm and the trade check
  failed with partner credits 5 -> 46.

## Harness result: 27 PASS / 0 FAIL (`.git/harness_r136_authtest3.md`, report 21:08:08)

- 2 clients joined; client ticks 174/175; **authority 19/0**; in-game trade PASS; trade
  accept wire PASS; trade cancel wire PASS; private-message wire PASS; sprint wire PASS; all
  other gates PASS. **0** `Fatal error` / `Ensure condition` in the server, client1 and
  client2 logs.
- This is the first passing 2-client harness run **with the host's auth failing and retrying at
  startup** (the KI-047 scenario): the T-215 packaged runs failed 21/27 and 22/27 in it; T-219's
  controlled attempt recovered the host but failed 19/27 on the discovery/trade race.

## Attempts summary

1. Attempt 1 (exe 19:53:34, pre-KI-048): real auth failure; retry 1/6 recovered the host
   1.9 s later -> KI-047 verified; harness 19/27 because discovery ran after the trade arm ->
   KI-048 found and fixed (`de8ce6f`).
2. Attempt 2: **false start** - the watcher matched the stale log (Nakama restarted 2 s after
   the stop); the new session had no auth-failure line; 27/27 was a normal run. Not counted.
3. Attempt 3 (this one, exe 20:51:57): logs deleted first; real failure; 27/27.

## Limits

- Controlled test ran the **dev** exe 20:51:57 (with uncommitted other-agent guild-UI code in
  the build); the packaged exe 19:53:34 predates the KI-048 fix - a repackage is owed to carry
  it.
- Detection was by a 300 ms log poll with a ~15 s observed lag (shared log read); Nakama
  restarted near the end of the retry budget, recovery worked at the 6th attempt.
- Retry exhaustion (Nakama never returns) was not tested.
