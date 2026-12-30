# Remote-client guild/market identity fix + client guild probe (T-235) — 2026-12-31

## Bug found: guild/market buttons only worked for the listen host

`ULFGuildWidget::GetLocalCharacterId()` / `ULFMarketWidget::GetLocalCharacterId()` read
`Character->GetPersistence()->GetCharacterId()` on the widget's local pawn. The client copy of
`ULFPersistenceComponent` is disabled on purpose (`BeginPlay`: "client (server owns saves)") and
never runs `ConnectAndLoad`, so **`CharacterId` is empty on every remote client**. Every mutation
handler (guild create/join, market list/buy) refused with `Your character is not loaded yet.`
before sending anything — only the listen host (whose component is the server one) could use
them. The visual/standalone checks and the earlier package runs never exercised a remote client.

The id is not needed client-side: `ALFPlayerController::ServerBackendRpc` already overwrites
`characterId` / `buyerCharacterId` / `sellerUserId` from the server's own persistence component
(T-223).

### Fix
- Removed the four local guards (`OnCreateClicked`, `OnJoinClicked`, `OnListClicked`,
  `OnBuyClicked`). The payload may carry an empty `characterId`; the server fills it in and
  answers `{"ok":false,"error":"not_ready",...}` while the character is still loading.
- Added `ServerBackendRpc` diagnostics: a warning when validation refuses, a request line
  (`LF BackendRpc: request N lf_guild_create for pawn ... (persistence present)`) and a reply
  line (`LF BackendRpc: reply N transport=ok (112 chars)`), plus a `CallBackendRpc` warning when
  no authenticated Nakama client exists.

## Client guild probe (proves the remote-client path)

`ALFAutoTestReporter` gains a client-side **GuildProbe** (stages 36–47 s, after every panel
probe) that on **each remote client**:
1. opens the real FRONTIER GUILDS panel with `ToggleGuild()`;
2. drives its own **Create guild** button (`ProbeRunAction("create", "Probe Guild", tag)` with a
   per-run `Q` + 4 hex tag); checks the panel status contains `Guild created` and the MY GUILD
   block contains `[TAG]`;
3. drives its own **Leave my guild** button; checks `left the guild` and `Not in a guild`;
4. closes the panel (each probe-created guild is disbanded).

`ULFGuildWidget` probe hooks: `ProbeRunAction`, `ProbeGetStatus`, `ProbeGetMyGuildText`,
`ProbePumpReplies`. The pump exists because **UMG widgets do not tick under `-nullrhi`** (the
headless harness): the first probe run (exe 01:11:28) showed the status stuck at `Creating
guild...` while the diagnostic logs proved the whole RPC round trip had worked (server request
line + client `reply 3 transport=ok (112 chars)`), so the probe now pumps the reply inbox itself.
`ALFPlayerController::GetGuildWidget()` exposes the widget to the probe.

Harness: new gate **Guild panel create/leave round trip** (`guild probe PASS - create round trip`
+ `... leave round trip`, no `GUILD PROBE FAILED`) -> **28 gates** (was 27).

## Verified (exe 01:32:40)

- **2-client harness: 28/28 gates, "Verdict: all checks passed"** (`.git/harness_guildprobe3.md`).
  Both remote clients logged
  `guild probe PASS - create round trip (status 'Guild created: Probe Guild [Q86D7]...')` /
  `[Q20C7]` and `guild probe PASS - leave round trip (status 'You left the guild. It had no other
  members and was disbanded.')`.
- Unreal automation **15/15 Success** (`.git/automation_probe2.log`).
- `-lfvisualqa` **19 shots** (`.git/lfqa_probe.log`).

## Not asserted / open

- Market list/buy/cancel click path has no probe yet (the same identity-guard fix applies to it);
  backend mutations stay covered by the market smoke test.
- Guild join and kick click paths are not probed (create + leave are); kick permissions stay
  covered by the guild smoke test.
- The probe creates and disbands a throwaway guild per client per run (audit rows only).
