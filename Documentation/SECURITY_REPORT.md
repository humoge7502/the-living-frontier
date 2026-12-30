# SECURITY REPORT — THE LIVING FRONTIER

**This file is an index + summary.** Policy and rules: [`SECURITY.md`](SECURITY.md). Open defects:
[`KNOWN_ISSUES.md`](KNOWN_ISSUES.md). Network contract: [`NETWORKING.md`](NETWORKING.md).
Raw evidence: `AUDITS/` and `.git/harness_*.md`.

## Threat model (what is defended today)

| Threat | Control | Evidence |
|---|---|---|
| Client writes its own inventory / credits / XP | `ALivingFrontierCharacter` mutators no-op without authority; harness gate "Client inventory writes refused" (every client attempts a direct write) | 2/5/10/15-client harness |
| Spoofed interaction / out-of-range gather / build / scan | Server RPCs re-trace from the server pawn and re-validate range, target, ownership, cost (`ServerInteract`, `ServerScan`, `ServerBuild*`, `ServerDemolish`, `ServerCraft*`, `ServerUseMedkit`, `ServerSetSprinting`) | Server authority checks 19 passed / 0 failed |
| Duplication via replay / rollback / stale saves | Idempotency keys, monotonic `seq`, `economyRevision` guard on every economy mutation (trade, transfer, **market**), compare-and-swap versions | persistence 21, economy 18, trade 56, market 61 checks |
| Market/trade fraud | Escrow at list/offer time; one atomic versioned batch on accept/buy; seller-only cancel; no self-buy; bounded payloads; `inventory_full` / `insufficient_credits` refusals | `nakama_market_smoke.mjs` incl. two-buyer race + conservation |
| Guild membership tampering | Guild record written only through compare-and-swap RPCs; leader-only kick, self-kick refused, 16-member cap, one guild per account, unique tags, bounded/normalised names; membership pointer self-heals; guild mutations share the 120/60 s per-account rate limit | `nakama_guild_smoke.mjs` 56 checks |
| Shared world document tampering | `lf_save_world` / `lf_load_world` restricted to the world-server Nakama account; other callers `forbidden` | authorization probe 22 PASS (checks 1-5 cover this, KI-032) |
| Cross-account data access | Character docs are user-scoped; a second account cannot read or overwrite another account's character; a character id from account A cannot be listed, bought with, cancelled, or used to create/join a guild by account B; a guild member cannot kick the leader | authorization probe 22 PASS |
| Chat abuse | Length/whitespace/rate limits, newline collapsing, server-owned sender name, local mute, backend archive delete (world account only), `/tell` target + text validation | chat validation refusals + chat smoke 19 |
| Unauthenticated RPC | Nakama requires a session for RPCs (HTTP 401 without token) | authorization probe |
| Secret leakage | `.env` git-ignored; secret pattern scan in CI; `.env.example` placeholders only | CI `backend-config` job |

## Open security-relevant gaps (truthful)

- **Dev-grade auth for the world account**: the game server signs in as `world_main@livingfrontier.local`
  with the shared dev password from config. Production needs real per-service credentials (KI-018 residual).
- **Guest identity**: a player who does not sign in uses a persisted local `Pilot-<hex>` name bridge;
  the server trusts the client-supplied Nakama session token over the reliable RPC (fine for a
  trusted listen host; a dedicated server needs real session validation on the wire).
- **Economy RPC rate limit** (added 2026-12-30): 120 requests per 60 s per account across
  `lf_transfer_credits`, `lf_trade_*` and `lf_market_*`, storage-backed (`lf_ratelimit`), fails
  open on a concurrent-call conflict; over-limit calls get `{ok:false, error:'rate_limited'}` and
  do not write. Basic abuse guard only — no per-IP limiting, no distributed bucket store, and the
  guild reads (`lf_guild_info/list/my`) are not covered by it (guild mutations are, since T-208).
- **Not cheat-proof**: no anti-cheat integration; a malicious client can still send arbitrary
  movement inputs (no speed/teleport anomaly detector beyond a world-bounds recovery clamp).
- **No player-facing moderation** (ban/mute/report UI); ops can read the audit log
  (`Tools/build-tools/ops_report.mjs`) and delete archived chat lines via `lf_chat_delete`.
- Real-renderer startup crash (KI-031) is a stability, not security, issue — see KNOWN_ISSUES.

## Verification commands

```
node Tests/run_backend_suites.mjs            # 7 suites / 181 checks incl. market + authorization probe
powershell -File Tools/build-tools/multiplayer_harness.ps1 -ClientCount 2 -RunSeconds 100
```
