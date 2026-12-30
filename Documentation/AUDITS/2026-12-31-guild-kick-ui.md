# Guild kick from the in-game panel + member userId in publicGuild (T-232) — 2026-12-31

## Why

T-220 shipped the FRONTIER GUILDS panel with list / my guild / create / join / leave, but
`lf_guild_kick` had no UI: `publicGuild()` in `Backend/nakama/index.js` returned member rows
without `userId`, and that account id is exactly the `targetUserId` the kick RPC requires.

## Changes

### Backend (`Backend/nakama/index.js`)
- `publicGuild()` members now include `userId` (the account id; also in `lf_guild_info`).
- Module version bumped: `lf_health.version` 8 -> 9, module log line
  `THE LIVING FRONTIER persistence module loaded (v9: + guild member userId for kick).`
- Nakama restarted; `/healthcheck` 200; log confirms v9 loaded.

### Test (`Tests/Integration/nakama_guild_smoke.mjs`)
- New check: `guild info members carry the account userId (the kick target)`.
  Guild smoke: **57 passed, 0 failed** (was 56). Full dev-stack runner: **8 suites, 268 checks,
  0 failed** (was 267).

### Client (`LFGuildWidget.h/.cpp`)
- New **KICK A MEMBER (LEADER ONLY)** section: `Member number from the MY GUILD list` input +
  `Kick member` button.
- `ParseMyGuild` numbers the member rows (`1. Aria  (leader)`, `2. Bram  (member)`), matching
  the new `ParseMyGuildMembers` (UserId / Name / Role) list the kick field indexes.
- `OnKickClicked`: refuses when not in a guild, for an out-of-range number, for the leader row
  ("The guild leader cannot be kicked - use Leave my guild instead.") and for a member with no
  userId; otherwise sends `lf_guild_kick` `{guildId, targetUserId}` through the existing
  `ServerBackendRpc` (already in the 7-id guild allowlist) and shows `Kicked <name> from the
  guild.` then refreshes. Backend enforces leader-only, not-self and membership.
- New helpers `ParseMemberNumber` (digits only, 1..Count) and `BuildKickPayload` (compact JSON).
- Automation test `LivingFrontier.Social.GuildWidgetHelpers` extended: numbered lines, member
  userId parsing, kick payload, member-number parsing.

## Verified (exe 00:37:13)

- Build Both OK.
- Backend: guild smoke **57/57**, default runner **8 suites / 268 checks / 0 failed** (Nakama v9).
- Unreal automation **15/15 Success** (`.git/automation_kick.log`).
- `-lfvisualqa` **19 shots** (`.git/lfqa_kick.log`, 00:40); `LFQA_18_guild_panel.png` reviewed:
  the KICK A MEMBER section (input + Kick member button) is present and the panel stacks
  cleanly with no internal clipping.

## Not asserted / open

- No scripted two-account playthrough that kicks a real member from the panel; the backend kick
  refusals/permissions stay covered by the guild smoke test (non-leader, self, non-member,
  leader promotion on leave) and the client handler is covered only by its unit-level helpers.
- Members show only name + role in the list (the kick targets by row number, not by account id).
