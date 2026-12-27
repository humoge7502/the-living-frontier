# 2026-12-27 — Settlements persisted as their own records + world-load race fix (KI-020 residual)

## What changed

1. **Backend (Nakama JS, `Backend/nakama/index.js`)**
   - `validateWorld` accepts an optional `settlements` array (`id`, `ownerId`, `founderName`,
     `anchor {x,y,z}`), with the same guard rails as structures: `isSafeId` on id/ownerId,
     `founderName` ≤ 32 chars, finite numbers, `|coord| ≤ MAX_COORD`; bounded by
     `MAX_SETTLEMENTS = 128`. Optional, so older documents (no settlements) still validate.
   - `lf_save_world` stores `settlements` in the world document; `lf_load_world` returns it.
   - Nakama restarted (module is a bind-mount) and reported healthy.
2. **Unreal (`ALFSettlementRegistry`)**
   - `SaveWorld` writes every settlement record (including those with 0 structures: claimed
     ground survives when the last building is demolished).
   - `HandleWorldLoaded` reads settlements before restoring structures, so each restored
     structure joins its stored settlement instead of founding a new one; merged (not reset)
     so a settlement founded before the document arrived is not discarded.
   - **Pre-load save race fixed.** The registry is lazily spawned and its auth+load can finish
     after the first build: observed in the restart test — self-check build at 8.4 s, world
     load completed at 11.1 s; the 2 s debounce fired at 10.84 s while `bWorldLoaded` was
     false, SaveWorld returned without writing and nothing re-armed → run 1 had *no* save
     line. Added `bSaveRequestedBeforeLoad`: `RequestWorldSave`/`SaveWorld` remember the
     request while not loaded and re-issue it once `HandleWorldLoaded` completes.
3. **Test coverage (`Tests/Integration/nakama_world_smoke.mjs`, 17 → 25 checks)**
   - settlement round-trips exactly; emptied settlement persists with zero structures;
     5 hostile settlement payloads rejected (bad id, empty owner, anchor out of rail,
     non-numeric anchor, settlements not an array); stored world unchanged after them.

## Evidence

- `node --check Backend/nakama/index.js` OK; Nakama restarted, healthy.
- Backend world suite: **25 passed, 0 failed** (after the extension; the 17 existing checks
  passed before extension too). Test document restored afterwards from a pre-test backup via
  a fresh-seq `lf_save_world` (backup had seq 1270; restored at seq 1280).
- Editor + Game targets build green.
- 2-client harness 70 s: **Verdict: all checks passed** (13/13) —
  `2026-12-27-settlement-persist-final.md`; earlier run after the backend/C++ change (before
  race fix) also 13/13: `2026-12-27-settlement-persist.md`.
- Live log after the change:
  ```
  LF World: restored 4 structure(s) and 3 settlement(s) from the world document (seq 1287).
  LF World: saved 4 structure(s), 3 settlement(s).
  LF World: save accepted by backend (seq 1288).
  ```
  DB check: `lf_world` value had `settlements` with 3 records (anchors/owners/founders).
- `world_restart_test.ps1` after the race fix:
  ```
  run1: LF World: restored 4 structure(s) and 3 settlement(s) ... (seq 1283)
        LF World: saved 4 structure(s), 3 settlement(s).  save accepted by backend (seq 1284)
        LF World: saved 5 structure(s), 3 settlement(s).  save accepted by backend (seq 1285)
  run2: LF World: restored 4 structure(s) and 3 settlement(s) ... (seq 1286)
  [PASS] Structures survived a server restart: 4 restored.
  ```
  (Before the race fix run 1 logged no save line at all — the script's PASS was only the
  `restored >= 1` check against old data.)

## Limits / not claimed

- The restart test still asserts only restored count ≥ 1; the "emptied settlement survives a
  server restart" property is proven at the backend API level (zero structures + settlement
  round-trip) and by the in-game log `restored ... and 3 settlement(s)`, not by a scripted
  in-game demolition-then-restart scenario.
- Settlement anchors restored from older docs are derived from restored structure order (the
  first structure in range); once persisted they stay fixed. `FindSettlementAt` is 2D, so the
  anchor Z does not affect territory.
- A save request made before the world is loaded in a **persistence-disabled** setup leaves
  `bSaveRequestedBeforeLoad` set harmlessly (no save is ever issued without a Nakama client).
