# 2026-12-28 - Chat archive moderation RPC `lf_chat_delete` (world-server only)

## Why

The chat archive (T-077) gave operators a persistent transcript, and `ops_report.mjs` (T-082)
could review it read-only, but there was no way to remove an abusive line from the archive: a
moderator with database access could edit storage by hand, but nothing validated or audited
that. KI-028 lists moderation actions as missing. This adds the smallest real archive-side
moderation verb and tests it.

## What changed

**`Backend/nakama/index.js`**:

- New RPC `lf_chat_delete`, registered in `InitModule`. World-server account only
  (`isWorldServerAccount`), like `lf_chat_load` / `lf_chat_append`; a normal player gets
  `forbidden` ("only the world server may moderate the chat archive").
- Payload `{ seq: positive integer }`; JSON object validation, `invalid_json` /
  `invalid_payload` / `invalid_chat_seq` for malformed input (0, negative, non-integer, missing
  all refused).
- Reads the archive (`readChatArchive`), finds the message with that `seq`, splices it out and
  writes the archive back with compare-and-swap (`version: existing.version`, conflict ->
  `conflict` error, as with append).
- **The monotonic `seq` counter is deliberately not lowered** when a line is deleted: the next
  append continues from the stored `seq`, so a deleted sequence number can never be reissued to
  a different message (the relay's `AcceptedCount` and restored history rely on monotonic seq).
- Deleting a sequence that is no longer present (already deleted/never existed) answers
  `{ ok: true, removed: false, seq, count }` rather than an error, so retries are idempotent.
- `lf_health` now reports `version: 6` and `chatModeration: true`.
- The module load log line now says v6; dev Nakama was restarted and its log shows
  `THE LIVING FRONTIER persistence module loaded (v6: +chat archive and chat moderation).` and
  `Registered JavaScript runtime RPC function invocation ... lf_chat_delete`.

**`Tests/Integration/nakama_chat_smoke.mjs`** (+7 checks):
- a normal player account is refused chat moderation (`forbidden`);
- invalid delete sequences are refused (0, negative, non-integer, missing);
- the world server can delete an archived line by its sequence number;
- the deleted line is gone from the archive and the seq counter is preserved;
- a later append continues the sequence and the deleted seq is not reissued;
- deleting an already-deleted/unknown sequence answers ok with `removed: false`;
- the post-delete archive holds only the new line.

## Verification (executed 2026-12-28)

1. `node --check Backend\nakama\index.js` exit 0; `node --check
   Tests\Integration\nakama_chat_smoke.mjs` exit 0.
2. Isolated fresh stack (project `lfci`, alt ports) started from `.git/ci_fresh_compose.yml`,
   then `node Tests/run_backend_suites.mjs --world http://127.0.0.1:17350 defaultkey`:
   **TOTAL: 9 suite(s) passed, 0 failed**; the chat suite now reports **19 passed, 0 failed**
   (was 12). Observed responses: delete by world server `{ok:true,removed:true,seq:1,count:0}`;
   load after delete `{ok:true,found:true,seq:1,messages:[]}`; next append `{ok:true,seq:2,count:1}`;
   second delete of seq 1 `{ok:true,removed:false,seq:2,count:1}`; player delete
   `{ok:false,error:"forbidden"}`.
3. Stack torn down with `down -v` (volume and network removed). Dev stack restarted to load the
   new module and answered `/healthcheck` 200; Nakama logs show v6 module load and the
   `lf_chat_delete` registration.

## Limits / notes

- Deletion only affects the **archive** (what is restored on the next server start). Lines
  already replicated to live clients stay in their in-memory transcript until they log out or
  the relay rotates its 8-line window; there is no live "delete for everyone" push.
- There is no in-game report button or moderator UI, no ban/mute of a player, and the archive
  is still one global channel (KI-028 stays open). The RPC must be invoked by the game/world
  server account (e.g. from a server-side tool or an operator using that account); normal
  players cannot call it.
- No automatic audit-log row is written for a chat deletion (the archive has no audit table
  entry; only the logger line `lf_chat_delete removed seq N` in the Nakama log). Adding it to
  `lf_audit_log` would be a sensible follow-up but the table's schema/owner is the persistence
  layer's, not changed here.
- Proof is on the throwaway fresh stack; the dev stack's archive was not modified by this test.
