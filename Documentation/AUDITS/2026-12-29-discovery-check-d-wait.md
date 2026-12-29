# Multiplayer harness run - 2026-12-29 12:23:48

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 128, client 2=tick 127 |
| Server authority checks | PASS | 19 passed, 0 failed |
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

## Feature under test - discovery check D waits for a second fresh client (T-148)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 12:20:50.
- What changed: `ALFAutoTestReporter::RunDiscoverySelfCheck` now checks whether a second connected character with an uncharted journal exists before running checks A-C. If not, it reschedules itself 2 s later, up to 10 times (`DiscoverySecondWaitRetries`), without mutating any state. Once a second fresh character is present it runs A-D in the same pass; if only one character is connected it proceeds after the wait and D skips as before. Test-only: `LFAutoTestReporter.h` (+3) and `LFAutoTestReporter.cpp` (+23).
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **19 passed / 0 failed**, trade accept/cancel PASS. Server log: `discovery self-check using uncharted site 'Site_Basin_Anomaly' (journal starts at 0)`, checks A/B/C pass, `discovery check D pass - second character charted the already-known site 'Site_Basin_Anomaly' (journal 0 -> 1, credits 0 -> 40)`, `discovery self-check complete - 4 passed, 0 failed (journal now 1 site(s))`.
- This closes the T-146 caveat: Run A previously passed all 26 gates but skipped D because client 2 was still joining; Run B had D pass but hit the intermittent trade-accept wire probe (KI-035). This run has both the full gate pass and A-D.
- Not asserted: dedicated-server build, rendered UI text, discovery via a client-originated ServerScan RPC (check D calls TryScanTarget on the second client pawn server-side).