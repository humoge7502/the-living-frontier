# Multiplayer harness run - 2026-12-29 08:33:39

- Clients launched: **25**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client6.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client7.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client8.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client9.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client10.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client11.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client12.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client13.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client14.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client15.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client16.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client17.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client18.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client19.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client20.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client21.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client22.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client23.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client24.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client25.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | FAIL | 15 'Join succeeded' event(s) on the server for 25 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | FAIL | client 1=tick 524, client 2=tick 524, client 3=tick 525, client 4=tick 525, client 5=tick 525, client 6=tick 525, client 7=tick 526, client 8=tick 525, client 9=tick 526, client 10=tick 525, client 11=tick 526, client 12=tick 526, client 13=tick 526, client 14=tick 526, client 15=tick 526, client 16=tick 0, client 17=tick 0, client 18=tick 0, client 19=tick 0, client 20=tick 0, client 21=tick 0, client 22=tick 0, client 23=tick 0, client 24=tick 0, client 25=tick 0 |
| Server authority checks | PASS | 17 passed, 0 failed |
| Client inventory writes refused | FAIL | 15 of 25 client(s) reported a refused write |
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

**Verdict: one or more checks failed - see table above. Not a multiplayer pass.**

---

## 25-client scaling attempt on the current build: NOT reached (T-126)

- Harness: `Tools/build-tools/multiplayer_harness.ps1 -ClientCount 25 -RunSeconds 100`, exe `LivingFrontier.exe` 2026-12-29 07:44:02 (same exe as T-120/T-123/T-124/T-125).
- Result: **15 of 25 clients welcomed after the 181 s startup wait**. Clients 1-15 saw 524-526 server ticks; clients 16-25 stayed at tick 0. Consequently `Clients connected` (15 of 25), `Server->client replication` and `Client inventory writes refused` (15 of 25) fail. This is an environment limit (KI-004, 24 GB machine), the same outcome as T-090 on the older build.
- Every server-side check passed: authority **17 passed / 0 failed**, harvest / demolish / trade request-accept-cancel wire probes, chat wire + refusals, sprint, all panel probes, world-event chat.
- **25-client scale is NOT claimed.** Current-build verified scale remains 2, 5, 10 and 15 clients (26/26 gates, authority 17/0). `RELEASE_CHECKLIST.md` row 5 keeps `25-client not reached (KI-004)`.
- Not asserted / not attempted: a code change to reduce client memory footprint; a dedicated-server run (blocked, KI-007).