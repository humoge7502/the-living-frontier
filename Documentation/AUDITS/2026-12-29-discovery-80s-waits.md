# Multiplayer harness run - 2026-12-29 13:25:59

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 132, client 2=tick 133 |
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

## Feature under test - KI-039: 80 s discovery waits (T-150)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 13:22:40.
- What changed: `RunDiscoverySelfCheck` retries up to 40 x 2 s for a client with an uncharted journal (was 10 x 2 s), and the second-fresh-character gate retries up to 40 x 2 s for check D (was 10 x 2 s). The exhausted warning now says no client with an uncharted journal connected within 80 s (connected pawns may all have full journals). Test-only: `LFAutoTestReporter.h/.cpp`.
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS; server log shows discovery self-check **A-D 4/0** including `check D pass ... journal 0 -> 1, credits 0 -> 40`. Clients joined after 2 s in this run.
- Slow-join verification: a separate manual session with clients started 50 s after the listen server bound also logged discovery A-D 4/0; see `2026-12-29-discovery-slow-join-80s.md`. On the earlier exe 13:09:41 with only the first wait raised, the same delayed-client setup ran A-C but skipped D at the 20 s second-fresh cap; that gap is why both waits were raised.
- Not asserted: dedicated-server build, rendered UI text; the manual slow-join session checked discovery logs only, not the 26 harness gates.