# 2026-12-28 — World RPCs were callable by any player; restricted to the world-server account (KI-032)

## Finding

`lf_save_world` and `lf_load_world` were registered in `Backend/nakama/index.js` with payload
validation only — no check of who is calling. They read/write the shared world document under the
Nakama system user id (`SYSTEM_USER_ID`), which is the document every server session loads.

Verified live: a freshly created ordinary player account (random email, any password) connected
over the realtime socket and called `lf_load_world`:

```
authenticated as normal player
lf_load_world as normal player -> ok: true found: true seq: 1385 structures: 8 settlements: 6
```

By the same code path (`saveWorld` has the identical entry conditions) any authenticated player
could also call `lf_save_world` with a schema-valid payload and overwrite the entire persistent
world (all settlements, ownership and structures of every player), or read the layout of every
player's buildings. This is a world-integrity / information-disclosure gap, not merely a dev
convenience: in a shared deployment every client holds a Nakama token.

## Fix (Backend/nakama/index.js)

- New `WORLD_OWNER_EMAIL = 'world_main@livingfrontier.local'` and `isWorldServerAccount(ctx, nk)`:
  resolves the caller's account via `nk.accountGetId(ctx.userId)` and accepts only the game
  server's own account (same email `ALFSettlementRegistry` authenticates with:
  `MakeAccountEmail("world_main", DevEmailDomain)`).
- `saveWorld` / `loadWorld` now return `fail('forbidden', ...)` and log a warning for any other
  caller. (All other RPCs already scope their storage access to `ctx.userId` — the caller's own
  data — so they were not affected.)
- `Tests/Integration/nakama_world_smoke.mjs` now signs in as the world-server account (it is the
  only legitimate caller); 25/25 checks still pass.
- Nakama restarted (module is a bind-mount) and reported healthy.

## Verification

- Before: normal player `lf_load_world` → `ok: true`, seq 1385, 8 structures, 6 settlements.
- After: the same probe (new random player account) → `ok: false` (forbidden).
- World integration suite as the world account: **25 passed, 0 failed**.
- The world document was backed up before the suite and restored afterwards through the world
  account (`lf_save_world`, seq 1393, 8 structures, 6 settlements confirmed in Postgres).
- The Unreal side is unaffected by design: `ALFSettlementRegistry` already authenticates as
  `world_main@livingfrontier.local` with the configured dev password — the same account the
  restored save used successfully.

## Limits / not claimed

- This is still a **dev credential** (shared dev password in config): anyone who knows it could
  log in as the world account. The guard stops ordinary players (who have their own tokens); it is
  not production authentication. Account-backed identity (KI-018) remains the real fix.
- No rate limiting / audit alerts for repeated forbidden attempts; only a warning log line.
- The probe and the world suite are read most of the time; the suite writes the world document
  (hence the backup/restore). No automated CI gate runs the probe; this is a manual evidence run.
