# 2026-12-28 — Stable local identity: clients reconnect as the same character (KI-030 / T-042)

## The defect (found last round)

KI-030: `ULocalPlayer::GetNickname()` returned the engine's platform nickname
(`<ComputerName>-<GUID>`), which becomes the login URL's `?Name=` option, the PlayerState display
name and — via the dev account bridge (KI-018) — the Nakama account and character id. A client
reconnecting (new connection or new process) got a new identity and a brand-new character.

## The fix

- New `ULFLocalPlayer : public ULocalPlayer` (`Game/Source/LFGameplay/Private/LFLocalPlayer.cpp`):
  `GetNickname()` returns a **persisted** id, `Pilot-<8 hex>`, stored once in the per-user
  `GameUserSettings.ini` (`[LFIdentity] Nickname=`), 14 chars (the server truncates the Name option
  to 20). The value is validated on read (prefix, length, safe chars) and regenerated if corrupt.
  Logs: `LF identity: created persistent nickname 'Pilot-...'` on first use and
  `LF identity: login nickname 'Pilot-...'` on every login.
- `Game/Config/DefaultEngine.ini`: `[/Script/Engine.Engine] LocalPlayerClassName=/Script/LFGameplay.LFLocalPlayer`.
- **Harness/probe exception**: `-lfephemeralidentity` makes `GetNickname()` fall back to the engine
  nickname, so the multi-process automated runs keep distinct per-connection players exactly as
  before (multiple clients on one machine must not collapse to one character). The harness now
  passes this flag to the server and clients (`Tools/build-tools/multiplayer_harness.ps1`).
- This is a **dev-grade** identity: it lives in local user settings and is not authenticated.
  The production fix is an account-backed identity (KI-018); this override is the seam for it.
- `Tools/build-tools/reconnect_test.ps1`: fixed a PowerShell bug where `Test-Path $file; Select-String`
  ran both statements (threw "path not found" while the server was still starting).

## Verification

`Tools/build-tools/reconnect_test.ps1` → `Documentation/AUDITS/2026-12-28-reconnect-after-identity-fix.md`
— **all 8 checks PASS, exit 0**:

```
[PASS] Server bound port 7777
[PASS] First client joined - identity = Pilot-7050E826
[PASS] First join reached persistence ready - Persistence ready for char_Pilot-7050E826 (loaded seq 3)
[PASS] First character saved - Save OK for char_Pilot-7050E826: saved seq 4 (applied=yes duplicate=no)
[PASS] Client process gone (disconnect)
[PASS] Reconnected client joined - identity = Pilot-7050E826
[PASS] Client identity survives a reconnect - Pilot-7050E826 -> Pilot-7050E826
[PASS] Reconnect loaded the existing character - ... char_Pilot-7050E826 (loaded seq 7)
```

(The first join itself loaded seq 3 from an earlier crashed run that had already created this
identity's character; the reconnect then loaded seq 7 — same character both times.)

Harness regression: 2-client, 100 s, with `-lfephemeralidentity`:
**Verdict: all checks passed**, 17/17 gates (`Documentation/AUDITS/2026-12-28-identity-harness-2client.md`).
Editor + Game targets build green.

## Limits / not claimed

- Identity is per installation (one Pilot- id for the machine), not per person: two humans sharing
  one Windows profile share a character. Not authenticated, not secure against spoofing.
- `-lfephemeralidentity` deliberately restores the old per-connection identity for automated runs;
  those runs are therefore not a test of reconnect identity.
- The old host identity (`Krishna-81EB8CE19089`) and its persisted settlement/character rows are
  untouched: the harness keeps using the ephemeral path, and real play with the stable id starts a
  new `Pilot-...` character.
- No UI for the identity; no account/login/character-selection (KI-018 remains open for production).
