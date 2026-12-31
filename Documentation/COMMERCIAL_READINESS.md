# COMMERCIAL READINESS — THE LIVING FRONTIER

Status 2026-12-31. **Verdict: not commercially releasable yet.** This document is the honest
commercial ledger: what exists, what is missing, and which numbers are assumptions rather than
results. It does not override `RELEASE_CHECKLIST.md` (release gates) or `KNOWN_ISSUES.md`.

## 1. What a publisher/investor can actually see today

- A playable PC vertical slice (one region, "Landing Basin") running on a local listen server:
  explore, harvest, scan/survey (12 discovery sites + journal/lore), craft (Survey Scanner, Field
  Medkit), build/demolish (Habitat, Aether Beacon with respawn anchor), 7-contract chain, 2
  rotating world events, creatures (grazer herd, predator), day cycle, 2 supply kiosks, credits,
  progression, 2-party trade, chat + private messages, guilds backend + panel, player market
  backend + panel, account sign-in/pilot creation.
- Verified multiplayer at 2/5/10/15 real client processes (listen server, one 24 GB laptop),
  30-gate 2-client harness, 15 Unreal automation tests, 8-11 backend suites (268 checks default /
  326 on a fresh stack), soak + backup/restore drill. Evidence: `TEST_RESULTS.md`,
  `PERFORMANCE_REPORT.md`, `AUDITS/`.
- A packaged Windows Development build (`Dist/Windows`, exe 02:22:39) and a reproducible
  build/cook/package pipeline (`BUILD_AND_RUN.md`).
- 20 rendered 1280x720 visual-QA screenshots regenerated on demand (`-lfvisualqa`).

## 2. What is missing for a premium release (gates not met)

| Area | State | Gap |
|---|---|---|
| Visual fidelity | Stylized low-poly prototype; art pass in progress | Production-grade art, animation, VFX, clouds/weather (KI-011, KI-043, KI-045) |
| Content volume | 1 region, 2 structure types, 2 creatures, 7 contracts | Premium playtime: more regions/creatures/building/economy depth |
| Audio | Synthesized placeholder set, never verified by ear | Production audio, mixing, verified playback |
| Platform | Windows Development exe only | Shipping configuration, installer, clean-machine test |
| Dedicated server | Blocked (KI-007) | Source-built engine or server-capable build for real hosted play |
| Store page | None | Capsule art, logo, description, screenshots from final art, trailer, tags, system requirements |
| Community | None | Website, Discord, feedback/bug channels, rules |
| Player research | None | Privacy-noticed telemetry or playtests |
| Legal | `IP_REGISTER.md` started | Entity, EULA/privacy, trademark clearance (KI-006), licence verification |

## 3. Publishing preparation checklist (Steam-style)

| Item | Status |
|---|---|
| Short description | Draft possible from `GAME_DESIGN.md`; not written as store copy |
| Long description | Not written |
| Feature list | Not written |
| Capsule/logo/key art | **None** (no logo or key art exists) |
| Screenshots | 20 QA captures exist but show prototype art; not suitable as store screenshots |
| Trailer | **None** (no capture tooling; no gameplay footage recorded) |
| Tags/categories | Not set |
| System requirements | **Must be measured**; only one laptop tested (RTX 5050 8 GB, 24 GB RAM) |
| Demo build | Packaged slice exists (`Dist/Windows`) — could become a demo after the art pass |
| Achievements | Not designed |
| Controller support | **None** (keyboard/mouse only) |
| Community/support pages | **None** |

No Steam/Epic submission has been made; no platform approval is claimed.

## 4. Pricing, platform and revenue assumptions (UNVALIDATED — arithmetic only, not a forecast)

No unit has been sold; no price has been tested; no demand signal exists (R-08). The table is a
spreadsheet skeleton: price × units × (1 − platform fee) × (1 − refund rate) − VAT/tax handling.

| Assumption | Value used | Note |
|---|---|---|
| Unit price | $24.99 (scenario) | Premium indie PC price band; untested for this game |
| Platform fee | 30 % | Typical store default; better tiers exist after revenue thresholds |
| Refund rate | 8 % (scenario) | Untested assumption |
| Taxes | Not modelled | Depends on store/entity and jurisdiction |

Worked example (pure arithmetic, **not** a projection): 10,000 units × $24.99 = $249,900 gross;
× 0.70 = $174,930 after platform fee; × 0.92 = ≈ $160,900 before taxes. At 2,000 units the same
formula gives ≈ $32,200. These numbers are assumptions, not results.

Revenue model: one-time premium purchase; no pay-to-win, no cryptocurrencies, no NFTs (design
rule in the master directive and `ECONOMY_DESIGN.md`). Post-launch: cosmetic/expansion DLC only
if the premium core proves out.

## 5. Budget / cost position

- **Actual spend to date: $0 on infrastructure** — everything runs on the owner's laptop with
  local Docker (Nakama/Postgres/Redis dev images) and the installed UE 5.7.4 + Blender 5.3.1.
  Labour is the owner plus AI coding agents; no invoices exist.
- **Planning lines (placeholder ranges, not quotes)**: art outsourcing/contractor artists
  (highest line), audio/music, QA/playtest, legal (entity, trademark, EULA/privacy), store
  capsule/trailer production, marketing, server hosting for any public test.
- **Hiring plan: none until there is demand evidence** (wishlists, playtest retention, or a
  publisher/investor commitment). The production scope that matters now is quality of the slice,
  not headcount.

## 6. Commercial risks

See `RISK_REGISTER.md` — the commercial ones are R-06 (content volume), R-07 (legal wrapper),
R-08 (no market validation), R-15 (packaged build lags the tree).

## 7. What would move this document the most

1. Finish the art pass and re-capture the visual-QA set → first screenshots that could face a publisher.
2. Repackage `Dist\Windows` and verify the packaged build (R-15).
3. Write store-copy drafts and an original logo/key art from the final art direction (ART_BIBLE.md).
4. Record a 60-90 s gameplay trailer from real play once art is representative.
5. Owner: entity + trademark + EULA/privacy before any public build.
