# Multiplayer harness run - 2026-12-29 09:18:55

- Clients launched: **2**
- Session duration: **100s**
- Server log: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\LivingFrontier.log`
- Client logs: `C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client1.log``, ``C:\Users\shubh\game\Game\Saved\Cooked\Windows\LivingFrontier\Saved\Logs\client2.log`

| Check | Result | Evidence |
|---|---|---|
| Clients connected | PASS | 2 'Join succeeded' event(s) on the server for 2 client(s) |
| Server net driver bound | PASS | IpNetDriver listening on port 7777 |
| Server->client replication | PASS | client 1=tick 131, client 2=tick 130 |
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

## Feature under test - map panel marks the supply kiosks as amber V (T-131)

- Build: Win64 Development, `LivingFrontier.exe` 2026-12-29 09:15:28. A first link attempt failed `LNK1104` against a concurrent build; the retry succeeded. The shared tree at build time held the other agent's uncommitted chat WIP alongside my map edit; the committed change is only `Game/Source/LFGameplay/Private/LFMapWidget.cpp` (+16/-1) plus docs.
- What changed: `ULFMapWidget::Refresh` adds a `TActorIterator<ALFVendorTerminal>` loop that draws each kiosk as `V` in amber (1, 0.75, 0.25) using the existing 24-slot `ObjectLabels` pool (structures, beacons and other players take the first slots, then the two kiosks). The header line now reads `... S = structure, B = Aether Beacon, V = supply kiosk, P = other player; YOU is your position.` Includes `LFVendorTerminal.h`. Complements the HUD compass `supply kiosk N m` fragment (T-130). Read-only presentation.
- Harness: 2 clients, 100 s -> **26/26 gates PASS**, authority **17 passed / 0 failed**, Map panel open/close probe PASS on both clients, demolish and all trade-wire gates PASS.
- Not asserted: rendered map pixels / the V marker text (no screenshot or OCR probe).