# Multiplayer harness run - 2026-12-29 22:26:09

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 141, client 2=tick 141 |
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

## Feature under test - map nearest uncharted signal marker (T-162)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 22:22:26, built with `-NoUBA`. The shared tree also held the other agent's uncommitted audio/`LFPlayerController` WIP at build time; my committed change is only `LFMapWidget.h` (+1) and `LFMapWidget.cpp` (+35/-3) plus docs.
- What changed: `ULFMapWidget` constructs an orange `?` marker (`UnchartedLabel`). `Refresh` finds the nearest `ALFDiscoverySite` that this character has not charted (2D distance from the pawn), positions the marker on the map plan, appends `?  Nearest uncharted signal  -  N m` to the legend, and collapses the marker when every site is charted. Hint text now reads `? = nearest uncharted signal`; legend title is `SITES & SIGNALS`. Numbered charted sites, structures, beacons, kiosks and players are unchanged. Presentation only; no gameplay state change.
- Harness: 2 clients joined after 5 s, 100 s -> **26/26 gates PASS**, authority **19 passed / 0 failed**, discovery self-check **A-G 7/0**, map panel open/close PASS. Server log ends `discovery self-check complete - 7 passed, 0 failed`.
- Not asserted: rendered map pixels or the actual `?` marker/legend text (no screenshot/OCR/widget-text probe); dedicated-server build.