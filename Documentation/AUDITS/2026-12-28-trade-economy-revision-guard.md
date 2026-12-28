# Multiplayer harness run - 2026-12-28 17:02:54

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 124, client 2=tick 124 |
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

**Verdict: all checks passed.**

## Root cause and fix (KI-034)

- **Root cause.** `lf_trade_offer` debits the offerer's stored credits into escrow without advancing the
  character `seq`, and `lf_save_character` only checked `seq`. Any autosave built from the pre-offer
  balance (the game server's debounced save, ~2 s after the previous change) was accepted after the
  offer and wrote the pre-offer credits back, undoing the escrow. Accepting the trade then paid the
  partner out of the restored balance - the observed offerer 1125 -> 1125, partner 5 -> 6 (one credit
  created from nothing). It was an economic-integrity defect, not only a test flake.
- **Fix.** Character documents now carry `economyRevision`. `lf_trade_offer`, `lf_trade_accept`,
  `lf_trade_cancel` and `lf_transfer_credits` bump it on every stored record they change.
  `lf_save_character` refuses a save whose `economyRevision` differs from the stored one with
  `economy_conflict` (replayed idempotency keys and stale sequences are still checked first). The
  game server echoes the revision in every save; on `economy_conflict` it reloads the stored
  document and re-saves from the backend's values, and after a successful offer it reloads the
  offerer immediately so local balance/inventory reflect the escrow at once.
- **Verified.** `node --check` clean on the module and test; Nakama restarted with the updated
  module. `Tests/Integration/nakama_trade_smoke.mjs` 56/56 checks PASS (13 new checks: a stale save
  after offer / accept / cancel is refused with `economy_conflict` and the balance stays at the
  escrowed / settled / refunded value; a save carrying the current revision is accepted; a reused
  sequence is still `stale_sequence`; a negative `economyRevision` is `invalid_economy_revision`).
  `Tests/run_backend_suites.mjs`: 6 suites, 136 checks, all PASS (persistence 21, economy 18,
  trade 56, characters 22, missions 11, world-event 8). Win64 build succeeded; 2-client 100 s
  harness 25/25 gates PASS, authority 10 passed / 0 failed. The server log shows the offer-time
  reload (`Reloaded ... after trade: credits=1132, seq 284`) and no `economy_conflict` or
  `Save rejected` lines.
- **Known-issue register.** KI-034 moved to Resolved.