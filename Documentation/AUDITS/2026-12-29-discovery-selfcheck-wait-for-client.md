# Multiplayer harness run - 2026-12-29 09:52:58

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 137, client 2=tick 137 |
| Server authority checks | PASS | 17 passed, 0 failed |
| Client inventory writes refused | PASS | 2 of 2 client(s) reported a refused write |
| Client->server RPC (KI-008) | PASS | RPC probe PASS - client-originated ServerInteract produced an authoritative harvest |
| Client->server demolish RPC | PASS | demolish probe PASS - client-originated ServerDemolish destroyed the probe structure |
| In-game trade (offer/accept/reload) | PASS | trade check PASS - offer accepted; credits moved and were reloaded into both characters |
| Client->server trade RPC | PASS | trade wire probe PASS - client-originated ServerRequestTrade produced a pending offer |
| Client->server trade accept RPC | PASS | accept wire probe PASS - client-originated ServerAcceptTrade settled the offer |
| Client->server trade cancel RPC | PASS | cancel wire probe PASS - client-originated ServerCancelTrade closed the offer |
| Client->server chat RPC | PASS | chat wire probe PASS - client-originated ServerSay published the marker under the client name |
| Chat validation refusals | PASS | refusal self-check PASS - empty, whitespace-only and oversized refused; newline collapsed |
| Client->server sprint RPC | PASS | sprint wire probe PASS - client-originated ServerSetSprinting raised the server pawn's MaxWalkSpeed |
| Settings panel (Escape open/close) | PASS | settings probe PASS - Escape handler opened and closed the panel on both clients |
| Settings quality preset applied | PASS | settings quality probe PASS - preset 1 applied and engine scalability level changed |
| Main menu open/close | PASS | main menu probe PASS - opened and closed on both clients |
| Inventory panel open/close | PASS | inventory probe PASS - opened and closed on both clients |
| Map panel open/close | PASS | map probe PASS - opened and closed on both clients |
| Social panel open/close | PASS | social probe PASS - opened and closed on both clients |
| Character sheet open/close | PASS | character sheet probe PASS - opened and closed on both clients |
| Settlement panel open/close | PASS | settlement probe PASS - opened and closed on both clients |
| HUD scale accessibility | PASS | hud scale probe PASS - 1.3 applied then restored on both clients |
| Mission panel open/close | PASS | mission probe PASS - opened and closed on both clients |
| Crafting panel open/close | PASS | crafting probe PASS - opened and closed on both clients |
| World event chat announcement | PASS | world event announced in the chat relay as FRONTIER |

**Verdict: all checks passed.**

---

## Feature under test - KI-037 fixed: discovery self-check waits for a client to join (T-137)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 09:47:40 (HEAD `365e50d` plus my `LFAutoTestReporter.cpp/.h` edits).
- Root cause: the previous run's log showed the skip fired at 04:04:42.122 while the first client joined at 04:04:42.770 - at the moment of the check only the server pawn existed and its persisted journal holds all nine sites, so the T-134 "try every connected pawn" fallback found no uncharted site.
- What changed: `RunDiscoverySelfCheck` now retries its 2 s timer up to 10 times while no connected pawn has an uncharted site (new `int32 DiscoverySkipRetries` member in `LFAutoTestReporter.h`), resets the counter when a site is found, and only logs the skip after the retries are spent.
- This run's server log (2 clients, 100 s): `discovery self-check using uncharted site 'Site_Basin_Anomaly' (journal starts at 0)`, `discovery check A pass - out-of-range scan refused`, `discovery check B pass - in-range scan recorded 'Site_Basin_Anomaly', journal 0 -> 1, credits 0 -> 40`, `discovery check C pass - repeat scan of a charted site paid nothing`, `discovery self-check complete - 3 passed, 0 failed (journal now 1 site(s))`. Harness **26/26 gates PASS**, authority **17 passed / 0 failed**.
- **KI-037 is resolved** and moved to the Resolved table in `KNOWN_ISSUES.md`. The scan gate is again re-exercised on every repeat run (on the freshly joined client, whose journal starts empty).
- Not asserted: nothing about the server character's own (full) journal - it keeps its nine sites; the check runs on a fresh client by design.