# 2026-12-28 — Reconnect probe: a reconnecting client gets a NEW identity (Gate C not met for clients)

## What was run

`Tools/build-tools/reconnect_test.ps1` — starts a listen server (`-lfautotest`), joins a client, kills
that client, starts a fresh client with the same command line, and reads the identities and
persistence lines from the server log. Output: `Documentation/AUDITS/2026-12-28-reconnect-probe.md`.

```
[PASS] Server bound port 7777
[PASS] First client joined - identity = Krishna-A6D1398545DA
[PASS] First join reached persistence ready - Persistence ready for char_Krishna-A6D1398545DA (new character)
[PASS] First character saved - Save OK for char_Krishna-A6D1398545DA: saved seq 1 (applied=yes duplicate=no)
[PASS] Client process gone (disconnect)
[PASS] Reconnected client joined - identity = Krishna-73D94B9B421C
[FAIL] Client identity survives a reconnect - Krishna-A6D1398545DA -> Krishna-73D94B9B421C
[FAIL] Character state survived the reconnect - ... char_Krishna-73D94B9B421C (new character)
```

Server log:
```
Join succeeded: Krishna-A6D1398545DA
Join succeeded: Krishna-73D94B9B421C     <- after kill + new client process
Persistence ready for char_Krishna-73D94B9B421C (new character)
```

## Finding

The engine gives each **client connection** a machine-generated identity `<ComputerName>-<GUID>`
(`Krishna-<32 hex>`), different on every connection. The game's dev account bridge (KI-018) derives
the Nakama account and character id from the PlayerState **display name**, so a reconnecting client
is a brand-new character: the previous character is never loaded, the old row is orphaned. The host
keeps a stable identity across runs (`Krishna-81EB8CE19089` in every session). So **Gate C's
"Disconnect and reconnect work / Reconnection restores valid player state" is NOT met for clients**.

An earlier revision of the probe passed `?Name=ReconnectProbe1` in the client travel URL; the engine
ignored it and logged `Name=Krishna-<guid>` on the Login request, so the identity cannot be pinned
from the URL today. The probe therefore observes the identity the engine actually assigns.

## Why it matters / what the fix is

- Character persistence by name works for the **host** and for any client that always gets the same
  name; it does not survive a client reconnect.
- Root fix: stable, account-backed identity (KI-018): authenticate the client (Nakama user id or a
  persistent local profile id sent to the server) and key the character row on that instead of the
  display name. That is an identity/auth change, not a one-line patch; not attempted in this round.

## Limits

- One client, one reconnect cycle, one run (the result is structural, not statistical).
- Server was a listen server with `-lfautotest` (self-checks running); the host was idle, the client
  was a `-lfautotest` client. The identity behaviour is the engine's normal join path for clients.
- The probe kills the client process; the same result is expected from any disconnect (a reconnect
  is a new connection and the engine generates the name for the connection).
- No automatic gate in the multiplayer harness was added; this probe is a separate script (exit 0
  only when reconnect restores the same character - currently exit 1 with the finding above).
