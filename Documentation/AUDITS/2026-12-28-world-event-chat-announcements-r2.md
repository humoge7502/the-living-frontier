# Multiplayer harness run - 2026-12-28 17:22:07

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 119, client 2=tick 119 |
| Server authority checks | PASS | 10 passed, 0 failed |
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

## Notes (T-076)

- The dynamic world event now speaks in the replicated chat transcript with the server-owned
  speaker `FRONTIER`: `Aether Bloom has begun - ferrite yield x2 for 45 s.`, `Aether Bloom has
  ended - ferrite yield is back to normal.`, `Salvage Rush has begun - harvest credits x2 for
  45 s.`, `Salvage Rush has ended - harvest credits are back to normal.`, and `... is underway -
  N s remaining.` when a persisted event is restored at server start.
- Implementation: `ALFChatRelay::AnnounceSystem` (server-only, normalises/bounds the text,
  publishes a `FRONTIER` line into the replicated `Lines` transcript, bumps `Revision`) is called
  from `ALFWorldEventDirector::BeginBloom/EndBloom/BeginSalvage/EndSalvage/RestorePersistentState`.
- First harness run (`2026-12-28-world-event-chat-announcements.md`) showed the announcement in the
  server log (`LF Chat: [SYSTEM] Salvage Rush has begun - harvest credits x2 for 45 s.`) but the
  new gate looked only for "Aether Bloom"; the persisted event schedule restored a Salvage Rush
  this session. The gate was widened to accept either event name and re-run: 26/26 gates PASS,
  authority 10 passed / 0 failed. Log evidence from the passing run: `LF Chat: [SYSTEM] Salvage
  Rush is underway - 43 s remaining.` then `... has ended - harvest credits are back to normal.`
