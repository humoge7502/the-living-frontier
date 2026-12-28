# 2026-12-28 - Persistent chat archive: relay mirrors accepted lines and reloads history on start (T-077)

## Why

KI-028: chat was one global channel with only the last 8 lines in memory (`ALFChatRelay::Lines`);
the transcript vanished on restart and nothing was stored for moderation. The relay comment even
said "The full transcript belongs in a backend archive, which is a later task".

## Backend (`Backend/nakama/index.js`)

- New storage collection `lf_chat`, key `chat_main`, under the system user id (same pattern as the
  world document) - **only the world-server account** (`world_main@livingfrontier.local`) may call:
  - `lf_chat_append` body `{ speaker, text }` -> appends `{ seq, speaker, text, at }`; FIFO capped
    at **200 messages**; returns `{ ok, seq, count }`; storage write is version-checked
    (compare-and-swap; a conflict returns `conflict`).
  - `lf_chat_load` body `{ limit? }` (1..200, default 200) -> `{ ok, found, seq, messages }` newest
    last.
- Validation: `invalid_chat_speaker` (1-40 chars), `invalid_chat_text` (1-160 chars),
  `invalid_chat_control` (control characters refused), `invalid_limit`, `invalid_json`,
  `invalid_payload`; non-world accounts get `forbidden` on both RPCs; unauthenticated HTTP 401.
- `lf_health` now reports `version: 5` and `chat: 'lf_chat'`.

## Game relay (`ALFChatRelay`, `LFGameplay/Public|Private/LFChatRelay.h/.cpp`)

- `BeginPlay` (server only, when persistence is enabled): creates a `ULFNakamaClient`, logs in as
  `world_main` (same dev-bridge identity as the world document), calls `lf_chat_load`; the parsed
  messages replace `Lines` (trimmed to the replicated `MaxRetainedLines = 8`, newest last), bump
  `Revision` and raise `AcceptedCount` to at least the archived seq so new line ids continue after
  the archive. Logs `LF Chat: restored N archived line(s) from the chat archive (seq X).`
  If the backend is unreachable the relay logs `LF Chat: archive offline (...)` and chat keeps
  working live-only, exactly as before.
- `Submit`: after a line is accepted and replicated, it is mirrored with `lf_chat_append`
  (best effort, non-blocking). A failure is logged (`LF Chat: archive append failed (...); the line
  was still replicated live.`) and never rolls back the live message.
- The 0.35 s per-speaker rate limit, 160-char limit, normalization and refusal behaviour are
  unchanged (all still covered by the harness chat probes).

## Tests / evidence (executed)

- **Backend** `node Tests/Integration/nakama_chat_smoke.mjs`: **12 passed, 0 failed** on the dev
  stack: world account authenticates; normal player authenticates; load answers ok with seq +
  messages; append returns next seq; load returns the line newest-last with speaker/text/seq/at;
  `limit: 1` returns only the newest; limit 0 and 201 refused (`invalid_limit`); empty/oversized
  text and speaker refused; control characters refused; archive unchanged after refusals; a normal
  player is refused append and load (`forbidden`); HTTP 401. The suite is added to
  `Tests/run_backend_suites.mjs` under `--world` (it writes the bounded chat archive).
- **Backend restart**: Nakama restarted on the new module; persistence smoke still 21/21.
- **Builds:** Editor and Game targets `Result: Succeeded`; game exe 17:16:27 postdates the chat
  relay edits (17:15:18).
- **In-game, two-client harness run** (`.git/harness_r88.md`, 100 s):
  - server log at session start:
    `LF Chat: restored 7 archived line(s) from the chat archive (seq 7).`
  - then the harness's chat lines were accepted and mirrored:
    `LF Chat: [Krishna-81EB8CE19089] one SomeoneElse: give me your credits` (normalized),
    `LF Chat: [Krishna-7FFC9D264C27] lf-chat-probe-marker`, `[Krishna-D73F21E7415E] ...`
  - Postgres: `lf_chat | chat_main | seq 10 | 10 messages` (newest: seq 10 from
    `Krishna-D73F21E7415E`, `lf-chat-probe-marker`).
  - server log: **0** `LF Chat: archive append failed`, **0** `archive offline`, **1** restore line.
  - Harness gates: 25 of 26 PASS in that run. The single FAIL was `World event chat announcement:
    no FRONTIER world-event line found in the chat relay log` - a new gate from the concurrent
    agent's then-uncommitted world-event chat announcement feature (T-076, committed as `b81e5b9`
    right after); it is unrelated to the chat archive (their feature was not in the tested exe).

## Limits

- The archive stores only lines the relay *accepted* (after normalization/limits) and keeps only
  the newest 200; older lines are dropped (no full unbounded transcript, no pagination beyond the
  newest 200).
- No moderation tooling yet (no review UI, delete/redact, report, mute, or admin RPC); the archive
  is the storage prerequisite for those. KI-028 remains partially open for moderation features
  and private messaging.
- Archive history is loaded once at relay `BeginPlay`; a client joining later receives only the
  replicated `Lines` (last 8) as before, not the 200-line archive.
- The relay's archive client uses the same shared dev world-account password as the world
  document; production would need proper service credentials (existing dev-only limitation).
- `lf_chat_append` is compare-and-swap; on a concurrent write it returns `conflict` and the relay
  logs an append failure (line remains live but is not archived). With one game server writing
  this does not happen in the runs above.
