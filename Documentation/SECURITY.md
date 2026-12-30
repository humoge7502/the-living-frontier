# SECURITY — THE LIVING FRONTIER

## Non-negotiables
- No secrets in git (`.env` ignored; `.env.example` has dev placeholders only — change before any shared deploy).
- Server validates identity, authorization, inventory, currency, crafting, progression, world changes.
- All DB access parameterized; all economic mutations transactional + idempotent + replay-safe.
- Rate limiting on auth/economy/social endpoints; audit logging on tool-driven and admin actions.
- Unreal MCP bound to localhost only (127.0.0.1:8000) — never publicly exposed; experimental surface.

## Before every commit
No hardcoded keys/passwords/tokens · inputs validated · no SQL concatenation · errors don't leak
internals/stack traces · no sensitive data in logs · credentials rotated if ever committed.

## Incident rule
Suspected exposure → stop, rotate the credential (history rewrite alone does not revoke), audit for repeats.
Production deploys, paid services and credential decisions require explicit owner approval.


## 2026-12-30 - Frontier Guilds RPCs (backend)

Seven new Nakama RPCs (`lf_guild_create/info/list/my/join/leave/kick`) implement persisted player
guilds: shared guild records in `lf_guild` (owner = system user, key = guildId, public read) and a
per-account membership pointer in `lf_guild_member`. The guild record is the single source of
truth and is only ever written compare-and-swap; the pointer is written after the guild write and
is self-healing (a pointer whose guild is gone or no longer lists the caller is cleared on the next
read/join). Rules: founder must own the character used; ids safe-bounded; name 1-32 chars with
control characters stripped/collapsed; tag 2-5 `[A-Z0-9]` unique; one guild per account; cap 16
members (`guild_full`); only the leader may kick (never self); leader leaving auto-promotes the
next member; last member leaving disbands and frees the tag; `guildId` is an idempotency key.
Audit rows `guild_create/join/leave/kick`. Verified `nakama_guild_smoke.mjs` 56/56 (incl. the
16-member cap, full cleanup and the shared rate limit), default runner 8 suites / 267 checks,
fresh isolated stack --world 11 suites / 323 checks (before the guild rate-limit test was added).
Rate limit: the guild-mutating RPCs (`lf_guild_create/join/leave/kick`) share the
per-account economy bucket added 2026-12-30 (120 / 60 s, `lf_ratelimit`); guild reads
(`info/list/my`) stay unlimited. Limits: no in-game UI, no invites/guild bank/ranks/chat channel.
Evidence: `AUDITS/2026-12-30-frontier-guilds-backend.md`.

## 2026-12-30 - economy RPC rate limit

Transfer / trade / market RPCs now share a fixed-window rate limit: **120 requests per 60 s per
account** (`lf_transfer_credits`, `lf_trade_offer/accept/cancel`, `lf_market_list/browse/buy/
cancel/my_listings`). The counter lives in Nakama storage collection `lf_ratelimit` (key = account
id) because Nakama's JS runtime freezes module-level bindings and runs a pool of VMs, so an
in-memory counter is neither writable nor shared. The bucket write is best-effort (a CAS conflict
on a concurrent call is ignored — the limiter fails open); over-limit calls return
`{ok:false, error:'rate_limited', message:'too many economy requests; retry shortly'}` and do not
write. First attempt with module-level state failed in the runtime with `TypeError: Cannot assign
to read only property` — recorded so nobody retries it. Verified by `nakama_market_smoke.mjs`
checks 59-61 (fresh account: first 120 requests allowed, 121-125 `rate_limited`, another account
unaffected) and a full runner pass (7 suites / 203 checks; fresh isolated stack with `--world`:
10 suites / 262 checks). Limits: per account only (no per-IP),
fixed window (burst at the window edge is possible), state is a database record per account
(one read + one write per economy call), not a substitute for an edge rate limiter.

## 2026-12-30 - Frontier Exchange market RPCs (backend)

Five new Nakama RPCs (`lf_market_list`, `lf_market_browse`, `lf_market_buy`, `lf_market_cancel`,
`lf_market_my_listings`) implement offline player market listings in collection `lf_market`
(permissionRead 2 — listings are public). Integrity: the listed stack is escrowed out of the seller
character at list time; `listingId` is an idempotency key; buy is one compare-and-swap batch over
buyer character, seller character and listing (two concurrent buyers cannot both win); every
mutation bumps `economyRevision` so a stale save is refused with `economy_conflict`; only the seller
may cancel; nobody buys their own listing; payloads are bounded (`count` <= 1e6, `price` <= 1e9,
safe ids only). Audit rows: `market_list/buy/sold/cancel`. Verified by
`Tests/Integration/nakama_market_smoke.mjs` 58/58 (incl. a two-buyer race and conservation checks)
and a restart-survival check; full runner 7 suites / 181 checks pass. Limits: no in-game UI, no rate
limiting, browse caps at the 100 records returned by one `storageList` call. Evidence:
`Documentation/AUDITS/2026-12-30-frontier-exchange-market.md`.

## 2026-12-28 - world-session RPCs restricted (KI-032)

`lf_save_world` / `lf_load_world` used to be callable by any authenticated player (payload validation only); a random player
account could read the shared world document and overwrite every player's structures/settlements. Both RPCs now require the
game server's own Nakama account (`world_main@livingfrontier.local`); other callers get `forbidden` and a warning log.
Still dev-grade: the world account's password is the shared dev password from config (KI-018 is the production fix), and
there is no rate limiting on repeated forbidden calls. Evidence: `Documentation/AUDITS/2026-12-28-world-rpc-access-control.md`.
