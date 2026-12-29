# Multiplayer harness run - 2026-12-29 17:47:05

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 134, client 2=tick 132 |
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

## Feature under test - runtime check F for The Whole Basin reward (T-155)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 17:43:08.
- What changed: discovery self-check F added to the second-character block of `ALFAutoTestReporter::RunDiscoverySelfCheck` (+66 lines; `LFMissionComponent.h` include). It backs up the client's completed-mission list and journal, adds `mission_first_light`, `mission_foothold`, `mission_cartographer`, `mission_frontier_steward`, `mission_long_survey`, writes a full journal from the collected `SiteIds`, captures credits/XP, calls `SecondPawn->GetMissions()->EvaluateNow()`, and requires `HasCompletedMission("mission_whole_basin")`, `GetLastCompletedCount() == 1`, credits +150 and XP +300. Missions, journal and credits are restored (XP not restored; ephemeral harness client).
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **19/0**, mission panel open/close PASS, trade accept/cancel PASS, discovery self-check **A-F 6/0**. Server log: `discovery check F pass - The Whole Basin completed on a full journal with all prerequisites, paying 150 credits / 300 XP (credits 40 -> 190, xp 800 -> 1100)` and `discovery self-check complete - 6 passed, 0 failed (journal now 1 site(s))`.
- Not asserted: persistence of the temporary mission/journal state (both restored before any save), rendered mission text/UI pixels, dedicated-server build. The Unreal automation suite (10/10, including Missions.ChainContract) was run on the earlier exe 17:18:26; this round's reporter-only change does not touch mission definitions, so it was not re-run.