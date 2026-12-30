# Frontier Guilds in-game panel (G) — T-220, 2026-12-30

## What existed

The Frontier Guilds backend was implemented and tested (T-197B, T-208: `lf_guild_create`,
`lf_guild_info`, `lf_guild_list`, `lf_guild_my`, `lf_guild_join`, `lf_guild_leave`,
`lf_guild_kick`, 16-member cap, tag uniqueness, leader auto-promotion, rate limit shared with the
economy bucket on mutations). The game client had **no** guild surface at all; the social panel
still said `Friends, parties and guilds are not implemented yet.`

## What was built

- **`ULFGuildWidget`** (all-C++ UMG, `LFGuildWidget.h/.cpp`): the Frontier Guilds panel opened with
  **G**.
  - MY GUILD — `lf_guild_my`: guild name `[TAG]`, leader, `N / 16 members`, member rows
    (`name (role)`), or `Not in a guild...`.
  - CREATE OR JOIN — name input + tag input + `Create guild`; tag input + `Join guild by tag`;
    `Leave my guild`.
  - GUILD DIRECTORY — `lf_guild_list` rows `[TAG] Name - leader X - N/16 members`, tag→guildId map
    for joining; `Refresh`; auto-refresh every 10 s while open (guild reads are not rate-limited).
  - `Close (G / Esc)`.
- **`ALFPlayerController`**: `ToggleGuild/OpenGuild/CloseGuild/IsGuildPanelOpen` (same pattern as
  the other panels), the `Guild` action mapped to **G** (`DefaultInput.ini`), Escape closes the
  panel before it opens Settings.
  - `ServerGuildRpc(int32 RequestId, FString RpcId, FString JsonPayload)` — Server, Reliable,
    **WithValidation**: the validator allowlists exactly the seven `lf_guild_*` RPC ids and caps
    the payload at 512 chars, so the RPC cannot be used as a proxy to any other backend RPC.
  - Implementation: on the server, `GetPawn()->GetPersistence()->CallBackendRpc(...)` (the
    SERVER's per-player Nakama session is the only authenticated one; the client copy of the
    persistence component is disabled by design) and answers with
    `ClientGuildReply(RequestId, bTransportOk, Json)`.
  - Client-side inbox: `ConsumeGuildReply` (the widget polls it each tick and matches request ids
    to what was asked: list / my / create / join / leave).
- **`ULFPersistenceComponent::CallBackendRpc`** — server-only helper around the per-player Nakama
  client (`CallRpc` + transport flag).
- **HUD legend**: second line now reads `... O social | G guild | K sheet ...` (verified in frame —
  still fully visible, not clipped).
- **Social panel text** now says `Guilds: press G for the Frontier Guilds panel. Friends and
  parties are not implemented yet.`
- **`LFVisualCapture`**: new `ELFCapturePanel::Guild` + shot `18_guild_panel` (18 shots total);
  `ApplyPanel` also closes the guild panel before opening another.
- **Automation test** `LivingFrontier.Social.GuildWidgetHelpers` (16 checks): name sanitation
  (mirrors `normalizeGuildText`), tag normalisation, guild id shape, JSON payload builders
  (quote-safe), directory / my-guild parsing, reply parsing (ok / error / transport).

## Verified (exe 20:51:57)

- Build Both OK (Editor + Game).
- **Unreal automation 14/14 Success** (`.git/automation_guild2.log`), including
  `LivingFrontier.Social.GuildWidgetHelpers`.
- **`-lfvisualqa` 18 shots** (`.git/lfqa_guild.log`, 20:56). `LFQA_18_guild_panel.png` shows the
  panel with **real backend answers**: `MY GUILD — Not in a guild. Create one below or join one
  from the directory.` and `GUILD DIRECTORY — No guilds yet - create the first one.` Both were
  produced by the full round trip `widget → ServerGuildRpc → server CallBackendRpc → Nakama
  lf_guild_my / lf_guild_list → ClientGuildReply → panel` in a standalone dev-bridge session.
- Backend coverage for the mutations and isolation is unchanged: guild smoke 56/56, authorization
  probe 22/22 (T-198B, T-208).

## Not asserted / open

- No scripted click test of Create / Join / Leave in a live session: the button handlers call the
  same `ServerGuildRpc` path the read round trip proved, and the backend mutations are covered by
  the guild smoke test, but the click itself has not been driven by a harness.
- `Kick` is not exposed in the panel: `lf_guild_info` / `lf_guild_my` return members without
  `userId`, so the client has no target id for `lf_guild_kick` (backend gap for a kick UI).
- Input placeholder text is low contrast (same class as the trade / main-menu fields).
- The panel is opaque and centered, so it covers the left HUD column where they intersect.
- Guild state is server-side only (Nakama); it is not replicated into the game world (no guild
  tags over heads, no chat channel).
