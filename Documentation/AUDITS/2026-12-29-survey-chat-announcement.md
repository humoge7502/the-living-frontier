# Multiplayer harness run - 2026-12-29 19:30:45

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 128, client 2=tick 129 |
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

## Feature under test - full-survey completion announced in chat as FRONTIER (T-157)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 19:27:14. Build note: two earlier foreground UBT runs spun in a UBA low-memory link-retry loop ("Low on memory (53.3gb/57.2gb)"); the job was cancelled and `Build.bat ... -NoUBA` succeeded. The shared tree also contained the other agent's uncommitted audio/creature WIP at build time; my committed change is only `LFDiscoverySite.cpp` and `LFAutoTestReporter.cpp` plus docs.
- Feature: `ALFDiscoverySite::Discover` after paying the full-survey bonus calls `ALFChatRelay::AnnounceSystem` with `<PlayerState name, or actor name if no PlayerState> charted every discovery site in the Basin.` It joins the shared chat relay as a FRONTIER system line, like world-event notices.
- Check E: `LFAutoTestReporter::RunDiscoverySelfCheck` captures `ALFChatRelay::AcceptedCount` before scanning the last site and requires exactly +1, the newest `Lines` entry Speaker `FRONTIER`, and text containing `charted every discovery site`; `bSurveyDone` includes this and the failure log reports `announced=%d`.
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **19/0**, trade accept/cancel PASS, mission panel PASS, **discovery self-check A-F 6/0** (E now includes the announcement). Server log: `LF discovery: LivingFrontierCharacter_2147482006 completed the survey (9/9 sites) - bonus xp 500, credits 200`, `LF Chat: [SYSTEM] Krishna-7AD0BAA54C09 charted every discovery site in the Basin.`, `discovery check E pass - full survey paid the site reward and completion bonus ...`.
- Not asserted: that specific FRONTIER line rendered on each remote client's chat HUD (the relay replication is exercised by the existing world-event chat announcement gate), rendered chat pixels, dedicated-server build.