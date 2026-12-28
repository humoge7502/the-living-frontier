# 2026-12-28 - Account-backed identity, pilot creation and pilot selection (KI-018, T-052)

## What was missing

`ULFLocalPlayer::GetNickname` gave every installation a stable `Pilot-<8 hex>` name, and
`ULFPersistenceComponent` derived the Nakama account and character id from that name
(`MakeAccountEmail` / `MakeCharacterId`). That fixed reconnect identity (KI-030) but there was
no way to sign in, no way to create or pick a character, and two players choosing the same name
would share one save (KI-018). The front end only offered Host / Join / Continue offline / Quit.

## What was added

### Backend (`4d4bc32`)

- `lf_list_characters` - returns `{ ok, characters: [{ characterId, name, level, xp, seq, updatedAt }] }`
  for the calling account only (`nk.storageList(ctx.userId, ...)`). Summaries only; inventories and
  positions are not exposed here. Handles both array and `{ objects, cursor }` result shapes and
  follows the cursor.
- `lf_create_character` - body `{ name }`. Validates 1-32 characters, rejects control characters,
  refuses duplicate names per account (case-insensitive), caps an account at 8 characters, chooses
  the id server-side (`char_<12 hex>`), writes a starter document (seq 1, level 1, xp 0, credits 0,
  no scanner, position 0/0/250, empty inventory/discoveries) and audits `create`.
- New suite `Tests/Integration/nakama_characters_smoke.mjs`: **22 passed, 0 failed** - fresh list
  empty, create returns a safe id + starter doc, distinct ids, summaries without inventory/position,
  duplicate names refused, empty/long/control-character names refused, non-object payload refused,
  six more characters up to the cap of 8 and a ninth refused (`too_many_characters`), other account
  sees its own empty list and cannot load A's character, same display name allowed on B, created
  character loads, accepts a seq-2 save, summary updates, stale seq-1 save refused with the stored
  doc unchanged, unauthenticated HTTP RPC returns 401.

### Game client/server (`37e475b`)

- `ULFNakamaClient::AuthenticateWithSession(token, uid, OnDone)` - joins an existing Nakama
  session by opening the realtime socket with `/ws?token=<jwt>`; no password needed. Added
  `GetAuthToken()`.
- `ULFAccountSubsystem` (GameInstance subsystem, in memory only): `SignIn` (Nakama email
  authenticate with `create=true`, i.e. sign in or create account), `RefreshCharacters`,
  `CreateCharacter`, `SelectCharacter`, `SignOut`, plus the selected pilot and character summaries.
  The session token is never written to disk.
- Front-end menu (`ULFMainMenuWidget`): "Sign in or create account" (email + password fields),
  signed-in summary, a pilot dropdown, a new-pilot name field + "Create pilot", "Sign out".
  When signed in, Host / Join / Continue require a selected pilot; a guest (not signed in) still
  proceeds exactly as before through the dev bridge.
- `ULFLocalPlayer::GetNickname`: a signed-in local player presents `Acct-<first 8 hex of uid>` as
  its login name (`-lfephemeralidentity` still wins for automation). The `Acct-` prefix tells the
  server-side persistence to wait for the real session and never fall back to a dev account.
- `ALFPlayerController::ServerProvideAccountSession` (Server, Reliable, WithValidation) carries
  token / uid / email / selected character id + name to the server's copy of the controller;
  repeated sends are idempotent. The local controller reads the subsystem on BeginPlay and again
  from the menu after sign-in, pilot creation and pilot selection. `ClearAccountSession` handles
  sign-out.
- `ULFPersistenceComponent`: when the controller has an account session it joins that session,
  loads/saves the **selected account character id** (not the name-derived dev id), and saves under
  the chosen pilot name. It waits for the session on an `Acct-` login instead of using the dev
  bridge. Switching to the account character disconnects the guest connection first and is
  deferred by 0.05 s so a socket is never closed inside the WebSockets manager tick.
  Sign-out switches back to the guest character. New accessors `GetCharacterId()`.
- Headless end-to-end hook: `-lfaccounttest=<email>:<password>` drives the real sign-in, list,
  create/select, session handoff, persistence load and an explicit `SaveNow()`, logs
  `LF AccountTest: PASS/FAIL ...` and exits. It bypasses the menu widget (no input simulation).

### Front-end safety (`4bb5df3`)

A standalone launch overlays the menu on a live world. `ALFCreature::FindNearestPlayerPawn` now
skips players whose `ALFPlayerController::IsMainMenuOpen()` is true, so wildlife cannot attack a
player who is still signing in or choosing a pilot.

## Evidence

Builds: `LivingFrontierEditor Win64 Development` Result: Succeeded; `LivingFrontier Win64
Development` Result: Succeeded (`Build.bat` logs in `.git/build_account*.log`).

### Headless account end-to-end (`-lfaccounttest`, `-nullrhi`, standalone process)

First login, fresh account `acct-e957f932aa@livingfrontier.local` (user `a5500777-b9fd-45e3-af9c-b94c92550654`):

```
LF Account: signed in ... (user a5500777-...).
LF AccountTest: PASS sign-in ()
LF Account: character list loaded - 0 character(s) for user a5500777-...
LF AccountTest: PASS character list ()
LF Account: created character 'Pathfinder' (char_782d4f60e634) ...
LF AccountTest: PASS create character ()
LF Account: session received on the game server for user a5500777-..., character char_782d4f60e634 ('Pathfinder').
Persistence: using the signed-in account session for char_782d4f60e634 (user a5500777-...) - character 'Pathfinder'.
Restored char_782d4f60e634: 0 stack(s), scanner=no, credits=0, level=1 xp=0, seq 1
Persistence ready for char_782d4f60e634 (loaded seq 1)
LF AccountTest: PASS persistence ready (char_782d4f60e634) ...
LF AccountTest: PASS account save landed - stored seq 2, status 'saved seq 2', character 'char_782d4f60e634'
LF AccountTest: RESULT PASS (character char_782d4f60e634).
```

Postgres row: `a5500777-...|char_782d4f60e634|Pathfinder|2|1|0|0` (user_id | key | name | seq |
level | xp | credits) - the character is stored under the account's Nakama user id.

That first run also logged one `Handled ensure: Array has changed during ranged-for iteration!`
from `FLwsWebSocketsManager::GameThreadTick` when the guest socket was closed synchronously inside
a websocket callback. Fixed by deferring the account switch (0.05 s timer). Every run below has
**ensure count 0**.

After the fix, fresh account `acct-ed54b0e1c1@livingfrontier.local` (user `baaca6c3-51b6-4dc1-ae26-f006c1dfea4c`):

```
LF Account: signed in ... (user baaca6c3-...).
LF AccountTest: PASS sign-in ()
LF Account: character list loaded - 0 character(s) ...
LF Account: created character 'Pathfinder' (char_79b6c2d5190e) ...
LF Account: session received on the game server ... character char_79b6c2d5190e ('Pathfinder').
Persistence: using the signed-in account session for char_79b6c2d5190e ...
Persistence ready for char_79b6c2d5190e (loaded seq 1)
LF AccountTest: PASS account save landed - stored seq 2, status 'saved seq 2' ...
LF AccountTest: RESULT PASS (character char_79b6c2d5190e).
```

Second process, same account and password (restart round-trip):

```
LF Account: signed in ... (user baaca6c3-...).
LF Account: character list loaded - 1 character(s) for user baaca6c3-...
LF Account: selected character char_79b6c2d5190e ('Pathfinder').
LF Account: session received on the game server ... char_79b6c2d5190e ...
Persistence: using the signed-in account session for char_79b6c2d5190e ...
Restored char_79b6c2d5190e: 0 stack(s), scanner=no, credits=0, level=1 xp=0, seq 2
Persistence ready for char_79b6c2d5190e (loaded seq 2)
LF AccountTest: PASS persistence ready ... status 'loaded seq 2' ...
LF AccountTest: PASS account save landed - stored seq 3, status 'saved seq 3' ...
LF AccountTest: RESULT PASS (character char_79b6c2d5190e).
```

Postgres row after: `baaca6c3-...|char_79b6c2d5190e|Pathfinder|3|1|0|0`. Logs:
`Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs/account_selftest.log`,
`account_selftest2.log`.

### Regression

- Backend after the character RPCs: `nakama_persistence_smoke` 21/21, `nakama_economy_smoke` 18/18,
  `nakama_trade_smoke` 43/43, `nakama_characters_smoke` 22/22, `nakama_authorization_probe` 8/8.
  (`nakama_world_smoke` was not re-run after this additive change; it passed 25/25 earlier in the
  round at `236c01b`.)
- Two-client harness, guest/dev-bridge path (no account signed in; `-lfephemeralidentity`):
  all 21 checks PASS, including replication (client ticks 107/108), 7 authority checks, RPC probes,
  trade, chat, sprint, settings, menu/inventory/map probes and the other agent's crafting probe
  (`.git/harness_accountregress.md`). The 12:31 run recorded in
  `2026-12-28-level-health-reward.md` also passed every gate on the binary that includes the
  creature menu-safety change.
- New menu runtime smoke: normal standalone launch (no `-lfautotest`) logs
  `LF MainMenu: constructed (account/pilot + Host / Join / Offline / Quit)` and `LF MainMenu: open`;
  no ensures.
- Menu-safety: before the creature change, with the menu open the predator took the idle player
  from health 100 to 16 within 60 s. After the change: 35 s menu-open run produced **0** player
  damage lines and creatures logged `nearest player none`; ensures 0.

## Limits / not verified

- The menu buttons and text fields are not driven by automated input in this round; the E2E hook
  bypasses the widget. The widget is compile-verified and its construction/open path is
  runtime-verified, but clicking Sign in / Create pilot through the UButton path is still a manual
  step.
- Sign-in is required each launch: the session token lives only in memory (no refresh/renewal
  token storage). No email verification, password reset or account settings.
- Nakama email/password auth runs over plain HTTP to the local stack (dev); production needs TLS.
- `ServerProvideAccountSession` trusts the token a client sends to the server controller. That is
  acceptable for a trusted listen-server host (the token only grants the account it belongs to and
  backend RPCs are scoped by it), but it is not a dedicated-server account authentication design.
- In-game display names remain the login identity (`Acct-<uid8>` for signed-in sessions, or the
  local `Pilot-...` if signed in inside an already-started standalone session); the chosen pilot
  name is stored in the character document (`name`). No in-game character switch screen.
- The guest path still uses the dev name bridge by design. Two signed-in accounts now get different
  `Acct-` identities even if they pick the same pilot name; the first 8 hex of a uid is not a full
  account id (a 32-bit collision is unlikely but not impossible) - settlement ownership still keys
  on the PlayerState name, not the full Nakama user id (KI-026 residual).
- Single selected character per session; up to 8 characters per account (backend cap).
- `-lfquitafter=<seconds>` only runs when `-lfautotest` is also present (the hook sits after the
  game mode's early return for non-autotest sessions) - noted during the menu smoke, not changed.
