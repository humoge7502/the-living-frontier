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


## 2026-12-28 - world-session RPCs restricted (KI-032)

`lf_save_world` / `lf_load_world` used to be callable by any authenticated player (payload validation only); a random player
account could read the shared world document and overwrite every player's structures/settlements. Both RPCs now require the
game server's own Nakama account (`world_main@livingfrontier.local`); other callers get `forbidden` and a warning log.
Still dev-grade: the world account's password is the shared dev password from config (KI-018 is the production fix), and
there is no rate limiting on repeated forbidden calls. Evidence: `Documentation/AUDITS/2026-12-28-world-rpc-access-control.md`.
