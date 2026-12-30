# DECISIONS — THE LIVING FRONTIER

**This file is the decision index.** Architecture Decision Records live in [`DECISIONS/`](DECISIONS/);
in-flight engineering choices are recorded in `CHANGELOG.md` and `TASK_REGISTRY.md` rows.

## ADRs (accepted)

| ADR | Title | Status | File |
|---|---|---|---|
| ADR-0001 | Production stack (free-first) | Accepted (Phase 0) | [`DECISIONS/ADR-0001-stack.md`](DECISIONS/ADR-0001-stack.md) |
| ADR-0002 | Nakama is the control plane, not the world simulator | Accepted (Phase 0) | [`DECISIONS/ADR-0002-nakama-not-simulator.md`](DECISIONS/ADR-0002-nakama-not-simulator.md) |
| ADR-0003 | Polished PC vertical slice before MMO scale / cross-platform | Accepted (Phase 0) | [`DECISIONS/ADR-0003-pc-slice-first.md`](DECISIONS/ADR-0003-pc-slice-first.md) |

## Recorded engineering decisions (newest first)

| Date | Decision | Why / evidence |
|---|---|---|
| 2026-12-30 | **Frontier Exchange is a Nakama-storage market (collection `lf_market`, 5 RPCs), not a new service.** Listings public-read; escrow at list; one CAS batch on buy; economyRevision guard. | Fits the Nakama control-plane rule (ADR-0002), reuses the trade escrow helpers, testable at the RPC layer. `AUDITS/2026-12-30-frontier-exchange-market.md`. Limits: browse scans <=100 records, no pagination, no UI yet. |
| 2026-12-30 | **Dedicated Server target: external blocker accepted.** Keep the listen-server host; do not attempt a source build on this 24 GB laptop. | Fresh UBT failure + engine source: `[InstalledPlatforms]` has no Server entry at any level; `IsRunningDedicatedServer()` is compile-time false for a Game target. `AUDITS/2026-12-30-ki007-dedicated-server-definitive.md`. |
| 2026-12-30 | **KI-042: harness trade-check arming waits up to 150 s** (was 20 s) for two ready persisted players. | 15-client startups take >60 s to settle; the old cap failed the gate with zero ready players. T-179. |
| 2026-12-30 | **Demolish self-check G re-places the owner pawn beside the built structure** before demolishing (predator knockback could push it out of range). | Test-only fix; the range refusal itself was correct. T-176, KI-041. |
| 2026-12-29 | **Trade/reload data-loss fix: `FlushSavesThen`** flushes pending autosaves before offer/accept; cancel left synchronous. | Reload after trade wiped sub-2 s gains (KI-038). Cancel residual documented. T-145. |
| 2026-12-29 | **Panel shortcuts rebindable via `[LFControls]`** in GameUserSettings; reserved keys refused. | Accessibility; harness probes follow configured keys. T-144. |
| 2026-12-28 | **Economy revision guard (`economyRevision`)** on character documents; save refused on mismatch. | Closed the KI-034 money-creation race between debounced saves and trade/transfer RPCs. T-074. |
| 2026-12-28 | **World RPCs restricted to the world-server account.** | Any player could read/overwrite the shared world document (KI-032). T-048. |
| 2026-12-28 | **Account-backed identity + pilot creation/selection**; guest dev-identity path kept for harness/tests. | KI-018 fix for signed-in play. T-052. |
| 2026-12-28 | **Authored Blender meshes replace blockout primitives; collision rebuilt as simple boxes.** | Auto-generated convex collision was 100x oversized and broke client spawns (KI-024). T-022. |
| 2026-12-27 | **`-lfautotest` sessions ignore the persisted world-event schedule** (deterministic 45 s first event). | Restores T-076 gate determinism. T-079. |

## How to add a decision

- Architecture-level, hard to reverse -> new ADR under `Documentation/DECISIONS/ADR-000N-<slug>.md`
  (Context / Decision / Consequences / Status) and add a row above.
- Tactical engineering choice -> record it in the `TASK_REGISTRY.md` row and a `CHANGELOG.md` bullet.
