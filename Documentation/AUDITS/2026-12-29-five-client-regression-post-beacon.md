# Multiplayer harness run - 2026-12-29 08:01:19

- Clients launched: **5**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client3.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client4.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client5.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 5 'Join succeeded' event(s) on the server for 5 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 148, client 2=tick 148, client 3=tick 148, client 4=tick 148, client 5=tick 148 |
| Server authority checks | PASS | 17 passed, 0 failed |
| Client inventory writes refused | PASS | 5 of 5 client(s) reported a refused write |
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

## 5-client scaling re-check on the current build (T-123)

- Harness: `Tools/build-tools/multiplayer_harness.ps1 -ClientCount 5 -RunSeconds 100`, exe `LivingFrontier.exe` 2026-12-29 07:44:02 (built from HEAD `152c48d`, i.e. after the Aether Beacon, supply-terminal (medkit + Ferrite cache kiosks), HUD prompts/objectives/compass, inventory and map changes; authority checks 1-18 in the server self-check).
- Result: **5 of 5 clients welcomed after 2 s** startup wait; each client reported 148 server ticks; **26/26 gates PASS**; authority **17 passed / 0 failed**; trade request/accept/cancel wire gates PASS; demolish probe PASS; chat wire + refusals PASS; sprint PASS; all panel probes PASS; world event chat gate PASS.
- This is the first 5-client evidence on the post-T-098 build. Earlier 5-, 10- and 15-client passes (T-087, T-088, T-089) were on older builds with authority 11/0. 10- and 15-client have not been re-run on this build; 25-client remains not reached (KI-004). `RELEASE_CHECKLIST.md` row 5 now reads accordingly.
- Not asserted: dedicated-server target (still blocked, KI-007); nothing beyond 5 clients on this build.