# 2026-12-29 - Trade reload no longer discards unsaved progress (T-145)

## Symptom (found while verifying T-144)

Running the 2-client harness on the current tree, the end-to-end trade gate failed on three
runs in a row (`.git/harness_r115_rebind.md`, `_rebind2.md`, `_default2.md`: **19 PASS / 7 FAIL**,
everything from `In-game trade (offer/accept/reload)` onward chained off), while an earlier run on
the same day was 26/26. Server log:

```
trade check armed - offerer 'LivingFrontierCharacter_2147482358' (1541 credits) offers 1 to
  partner 'LivingFrontierCharacter_2147482098' (70 credits)
Trade accepted: Krishna-81EB8CE19089 gave 1, received 0.
Reloaded char_Krishna-2EDB9E644EEC after trade: credits=1, seq 1
TRADE CHECK FAILED - status 'accepted', offerer credits 1540 (was 1541),
  partner credits 1 (was 70)
```

The partner was a fresh character (new identity every run). It had just earned 70 credits in
the same second: the discovery self-check (T-137 now runs on a freshly joined client pawn) gave
+40 (5 -> 45) and First Light gave +25 (45 -> 70). Its persisted document still held the earlier
value (credits 1, seq 1); the persistence debounce is 2 s, so the save would land after the trade.

## Root cause

`ALFGameplay` trade flow: `ALFTradeSession::HandleOfferRequest` / `HandleAcceptRequest` call the
backend trade RPC immediately, and on success call `ULFPersistenceComponent::ReloadAfterTrade()`.
The backend settles a trade against the **stored** documents; `ReloadAfterTrade` then replaces
the local credits/inventory/XP/discoveries with the stored document. Any in-memory gains that
had not yet been written (debounced autosave pending) were therefore wiped by the post-trade
reload. This affects real players too: earn credits/items and trade within ~2 s of the last save.

The harness made it visible because T-137 moved the discovery self-check onto a fresh client
pawn, which then earned credits right before the trade check; the timing is tight enough that
the gate passed earlier the same day and failed later (a race, not a deterministic break).

## Fix

- **`LFPersistenceComponent.h/.cpp`**: new `FlushSavesThen(TFunction<void()> Next)` plus
  `bFlushWaiting` / `FlushDoneCallback`. If the document is dirty, `SaveNow()` is called
  immediately (bypassing the debounce); if a save is in flight it waits. `TickComponent` runs
  `Next` once no save is in flight and the document is clean (or the component is not Ready).
  When nothing is pending, `Next` runs synchronously.
- **`LFTradeSession.cpp`**: `HandleOfferRequest` flushes **both** the offerer's and the partner's
  pending saves (`FlushSavesThen` on both, counting down to zero) before calling
  `Requester->TradeOffer(...)`. `HandleAcceptRequest` flushes both parties before calling
  `Requester->TradeAccept(...)`. Callbacks were renamed (`Self` -> `Reply`) to avoid shadowing
  the outer locals. `HandleCancelRequest` is intentionally left synchronous: it only returns the
  escrow and the harness chains the next wire probe 2 s after the offer probe; flushing there
  delayed the cancel past that window and made the accept-wire probe arm while a trade was still
  pending (seen in `.git/harness_r115_rebind3.md`, 21/5). **Known residual:** a cancel can still
  reload and lose unsaved in-memory gains of a party that traded within the save window; only
  offer and accept are protected.

## Verification (executed 2026-12-29)

- **Build**: `build.ps1 -Target Both` -> Editor Succeeded, Game Succeeded (exe 11:28:30), then
  again after reverting the cancel flush (exe 11:49:02), both exit 0.
- **Harness after the fix, default config** (`.git/harness_r115_tradefix.md`, exe 11:28:30):
  **26/26 gates PASS**, authority 19 passed / 0 failed. Server log:
  `trade check PASS - offer accepted and reloaded; offerer credits 1556 -> 1555, partner 70 -> 71.`
  `Reloaded char_Krishna-5A0E10504A97 after trade: credits=71, seq 1`.
- **Harness after the fix + cancel flush reverted, `InventoryKey=U` config**
  (`.git/harness_r115_rebind4.md`, exe 11:49:02): **26/26 gates PASS**, authority 19/0, trade
  PASS, inventory probe PASS with U, all trade wire probes (offer/accept/cancel) PASS.
- Before the fix the trade check failed 3 times in a row (19/7 x3, see symptom); after the fix it
  passed in both runs. The automation suite (10/10) was run before this change; the persistence
  and trade files are not covered by an automation test.

## Limits / notes

- The flush waits for the autosave round trip before the trade is sent; in the harness this is a
  few milliseconds when nothing is dirty and one save round trip when dirty (no timing numbers
  were recorded).
- No automated test exercises `FlushSavesThen` directly; evidence is the harness trade check
  before/after and the server log lines above.
- Cancel path residual (see above). A trade that is refused/failed after the flush leaves the
  character saved (harmless).
