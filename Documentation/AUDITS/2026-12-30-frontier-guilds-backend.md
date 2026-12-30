# Frontier Guilds — persisted player organizations (backend), 2026-12-30

Seventh RPC family in `Backend/nakama/index.js` (module log now `v8: + Frontier Guilds`,
`lf_health` version 8 with `guilds: "lf_guild"`, `guildRpc: true`). Backend-only, like the market
and trade before their UI: there is no in-game guild panel yet.

## RPCs

| RPC | Body | Effect |
|---|---|---|
| `lf_guild_create` | `{ guildId, name, tag, characterId }` | Founder creates a guild. `guildId` is the idempotency key (replay by the same founder = `duplicate:true`; a different account gets `guild_exists`). Name normalised (control chars -> space, whitespace collapsed, 1-32 chars), `tag` 2-5 `[A-Z0-9]` upper-cased, unique across guilds. One guild per account. Caller must own `characterId`. |
| `lf_guild_info` | `{ guildId }` | Public sheet: `{guildId, name, tag, leaderName, memberCount, maxMembers:16, createdAt, members:[{name, role, characterId, joinedAt}]}` or `{found:false}`. |
| `lf_guild_list` | `{}` | Up to 50 summaries (guildId, name, tag, leaderName, memberCount), sorted by member count desc. |
| `lf_guild_my` | `{}` | Caller's guild via the membership pointer, or `{inGuild:false}` (self-heals a stale pointer). |
| `lf_guild_join` | `{ guildId, characterId }` | Join an open guild (cap 16). Re-join of the same guild is `duplicate:true`; membership in another guild is `already_in_guild`; full is `guild_full`. |
| `lf_guild_leave` | `{ guildId }` | Leave. The leader leaving promotes the next member (`newLeaderName`); the last member leaving disbands the guild (record deleted; the tag becomes reusable). |
| `lf_guild_kick` | `{ guildId, targetUserId }` | Leader only (`not_leader`), not self (`cannot_kick_self`), target must be a member (`member_not_found`). Kicked member's pointer is cleared. |

## Storage model and integrity

- `lf_guild` — one shared record per guild, owner `SYSTEM_USER_ID`, key = `guildId`,
  `permissionRead: 2` (public guild data), `permissionWrite: 0`.
- `lf_guild_member` — one pointer per account, owner = the account, key `guild` ->
  `{ guildId, joinedAt }`, `permissionRead: 1`.
- The guild record is the single source of truth and is always written **compare-and-swap**
  (version); concurrent joins/kicks/leaves cannot lose a member (the loser gets `conflict`).
- The pointer is a lookup index written after the guild write. If a pointer write/delete fails or
  races, the next `lf_guild_my` / `lf_guild_join` / `lf_guild_create` treats a pointer whose guild
  is gone or no longer lists the caller as stale and clears it (self-healing). This keeps a
  two-record operation recoverable without a cross-record transaction.
- Audit rows: `guild_create/join/leave/kick:<guildId>` in `lf_audit_log`.
- Validation: `guildId`/`characterId` `[A-Za-z0-9_-]{1,40}`; `targetUserId` non-empty <= 64;
  `invalid_json` / `invalid_payload` / `invalid_guild_id` / `invalid_name` / `invalid_tag` /
  `character_not_found` / `tag_taken` / `already_in_guild` / `guild_not_found` / `guild_full` /
  `not_in_guild` / `not_leader` / `member_not_found` / `cannot_kick_self` / `conflict` error codes.

## Verification (executed 2026-12-30)

- `node --check Backend/nakama/index.js` -> OK; `docker compose restart nakama` -> healthy; Nakama
  log: `THE LIVING FRONTIER persistence module loaded (v8: + Frontier Guilds).`
- New `Tests/Integration/nakama_guild_smoke.mjs` (throwaway accounts: founder, bob, carol, dave +
  15 filler accounts) -> **SUMMARY: 53 passed, 0 failed** on the first run:
  create + idempotent replay; cross-account `guildId` reuse refused; one-guild-per-account;
  tag validation (length, symbols) and case normalisation; blank/33-char name refused; name
  control-character normalisation (`  Night\tWatch\n` -> `Night Watch`); unsafe id; unknown
  character; duplicate tag; info/list/my views; join rules (already_in_guild, duplicate re-join,
  unknown guild/character, unsafe payload); kick rules (not_leader, cannot_kick_self,
  member_not_found, leader kick clears the target's pointer and sheet); leave rules (not_in_guild,
  leader auto-promotion to `Cora`, last member disbands); disbanded guild leaves info and list;
  tag reusable after disband; **16-member cap** reached with 15 fillers, 17th join `guild_full`,
  sheet shows `memberCount 16 / maxMembers 16`; test disbands every guild it creates (final
  `lf_guild_list` has no `runId` guilds left).
- Default runner (`node Tests/run_backend_suites.mjs`, dev stack) -> **8 suites, 256 checks,
  0 failed** (persistence 21, economy 18, trade 56, market 61, guilds 53, characters 22,
  missions 11, authorization 14).
- Fresh isolated stack (`lfci2`, alternate ports) `--world` -> **11 suites, 315 checks, 0 failed**
  (adds world 25, world_event 15, chat 19; log
  `.git/fresh_stack_world_suites_guilds_2026-12-30b.log`). NOTE: the first fresh-stack attempt
  failed trade + market in `authenticate` with `fetch failed` after 80-106 s timeouts while the
  concurrent agent was running a heavy Unreal build (3.6 GB free RAM); the immediate re-run on a
  brand-new stack passed 11/11 — recorded as a machine-load flake, not a backend regression.

## Limits / not done

- **No in-game guild UI / C++ client RPCs** — backend reachable only through the Nakama RPCs.
- No guild bank, perks, chat channel, ranks beyond leader/member, invitations (join is open), or
  guild-vs-settlement ownership; no kick-by-character-id (kick takes the account id, which the
  public sheet does not expose — an in-game UI would need a member lookup by name).
- `lf_guild_list` scans at most the 100 guild records returned by one `storageList` call.
- Guild **mutations** (`lf_guild_create/join/leave/kick`) share the per-account economy rate limit
  (120 / 60 s, `lf_ratelimit`, added 2026-12-30 T-208: after 120 guild calls a fresh account gets
  `rate_limited` on calls 121-125 while another account still works; guild reads stay unlimited).
  A spammer can still create/leave repeatedly within the bucket; each cycle is bounded by
  one-guild-per-account and tag uniqueness.
- One guild per account; no character-level membership within an account.
