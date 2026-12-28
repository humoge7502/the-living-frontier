# 2026-12-28 — Backend authorization probe: negative-path access control (T-049)

## What was added

`Tests/Security/nakama_authorization_probe.mjs` — a negative-path companion to the smoke suites.
It proves that illegitimate calls are *refused* (the smokes only prove legitimate ones work):

1. the HTTP API rejects an unauthenticated account request (401)
2. the world account (`world_main@livingfrontier.local`) can read the world document
3. a normal player account is refused `lf_load_world` (`forbidden`)
4. a normal player account is refused `lf_save_world` (`forbidden`) — the attempted payload is the
   *current* world document at seq+1, so an accidental success would not destroy anything
5. the world document is unchanged after the refused write (same seq read back as the world account)
6. account A can save its own character
7. account B gets `found: false` for account A's character via `lf_load_character`
8. account B writing the same `characterId` stores its own row and leaves A's document untouched
   (A's FerriteShard count still 7, not B's 99)

## Result (local Docker stack)

```
PASS  HTTP API rejects unauthenticated account request — status 401
PASS  world account can read the world document — seq 1403
PASS  normal player is refused lf_load_world — {"ok":false,"error":"forbidden",...}
PASS  normal player is refused lf_save_world — {"ok":false,"error":"forbidden",...}
PASS  world document unchanged after the refused write attempt — seq 1403 -> 1403
PASS  account A saves its character — {"ok":true,"applied":true,"duplicate":false,"seq":1}
PASS  account B cannot read account A's character through lf_load_character — {"ok":true,"found":false}
PASS  account B writing the same characterId does not touch A's document — A inventory count now 7

SUMMARY: 8 passed, 0 failed
```

A first run failed only because the probe read `inventory` at the wrong level of the
`lf_load_character` response (`{ ok, found, character: {...} }`); fixed in the probe, not the backend.

## Limits / not claimed

- Negative-path coverage is selective: world RPCs, unauthenticated HTTP, cross-account character
  isolation. Trade RPC authorization (non-party cancel/accept), rate limiting and replay of
  economy RPCs are covered (if at all) by the existing smoke/security work, not by this probe.
- The probe creates two throwaway dev accounts and one character document per run; it leaves the
  world document untouched (seq checked).
- Dev authentication only (email/password bridge, KI-018): a player who knows the world account's
  password could still authenticate as it.
- Not wired into CI; run manually (`node Tests/Security/nakama_authorization_probe.mjs`).
