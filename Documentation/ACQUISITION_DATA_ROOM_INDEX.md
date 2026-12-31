# ACQUISITION DATA ROOM INDEX — THE LIVING FRONTIER

Status 2026-12-31. A structured index of what exists in this repository for buyer diligence,
and — plainly — what does not exist yet. Nothing here is fabricated: a missing item is listed as
**MISSING**. Companion registers: `IP_REGISTER.md`, `RISK_REGISTER.md`, `COMMERCIAL_READINESS.md`.

Root: `C:\Users\shubh\game` (git branch `feat/phase0-foundation`; remote
`github.com/humoge7502/the-living-frontier`, branch not yet pushed).

## 1. Corporate

| Item | Where / state |
|---|---|
| Legal entity, incorporation, bylaws | **MISSING** — no company exists |
| Founder agreement | **MISSING** |
| Jurisdiction / registered address | **MISSING** |

## 2. Shareholders

| Item | Where / state |
|---|---|
| Shareholder register | **MISSING** (single owner, no shares issued) |

## 3. Capitalisation

| Item | Where / state |
|---|---|
| Cap table | **MISSING** |
| Options / warrants / convertible notes | **MISSING** (none exist) |

## 4. Intellectual property

| Item | Where / state |
|---|---|
| IP ownership & provenance register | `Documentation/IP_REGISTER.md` |
| Per-asset licence rows | `Documentation/ASSET_LICENCES.md` |
| Asset generators (provenance evidence) | `Art/Source/*.py`, `Tools/world-generator/make_landing_basin.py` |
| Lore / world bible | `Documentation/WORLD_LORE.md`, `CHARACTER_BIBLE.md`, `CREATURE_BIBLE.md` |
| Art direction | `Documentation/ART_BIBLE.md` |
| Trademark search / filings / domains | **MISSING** (KI-006: working title unverified) |
| Contributor / employment IP assignments | **MISSING** (no contributors besides the owner) |
| AI-assisted asset register | `IP_REGISTER.md` §2 |

## 5. Technology

| Item | Where / state |
|---|---|
| Architecture | `Documentation/ARCHITECTURE.md`, `TECHNICAL_DESIGN.md`, `DECISIONS/ADR-0001..0003` |
| Multiplayer design | `Documentation/NETWORKING.md` |
| Security | `Documentation/SECURITY.md`, `SECURITY_REPORT.md` (tests: `Tests/Security/`) |
| Performance | `Documentation/PERFORMANCE.md`, `PERFORMANCE_REPORT.md` |
| Build / run / package / art pipeline | `BUILD_AND_RUN.md`, `Tools/build-tools/` |
| Operations (backup/restore, runbooks) | `Documentation/OPERATIONS.md`, `DEPLOYMENT.md` |
| Source code | `Game/Source` (8 modules, ~26.5k lines C++), `Backend/nakama/index.js` (~2.5k lines) |
| Tests | `Tests/Integration/*.mjs` (10 suites), `Tests/Security/`, `Tests/Performance/`, `Game/Source/**Test.cpp` (15 automation tests), `Tools/build-tools/multiplayer_harness.ps1` (30 gates) |
| Evidence log | `Documentation/AUDITS/` (330+ dated reports), `CHANGELOG.md` (1,400+ lines), `Documentation/TEST_RESULTS.md` |
| CI configuration | `.github/workflows/ci.yml` (backend jobs validated locally; Unreal job disabled — no runner) |
| Database schema / migrations | `Backend/migrations/001_init.sql`, `002_character_persistence.sql` |

## 6. Product

| Item | Where / state |
|---|---|
| Game design | `Documentation/GAME_DESIGN.md`, `ECONOMY_DESIGN.md`, `PRODUCTION_ROADMAP.md`, `ROADMAP.md` |
| Feature state (verified vs open) | `CURRENT_STATUS.md`, `Documentation/TASK_REGISTRY.md` (T-001..T-248) |
| Release gates | `Documentation/RELEASE_CHECKLIST.md` (verdict: NOT RELEASE-READY) |
| Known defects | `Documentation/KNOWN_ISSUES.md` (KI-004..KI-049) |
| Accessibility / platform | `Documentation/ACCESSIBILITY.md`, `PLATFORM_SUPPORT.md` |
| Builds | `Dist/Windows` (packaged Development candidate, exe 02:22:39) + previous packages |
| Visual evidence | `-lfvisualqa` 20 shots (regenerate) + `Documentation/AUDITS/` image reviews |

## 7. Commercial

| Item | Where / state |
|---|---|
| Commercial readiness ledger | `Documentation/COMMERCIAL_READINESS.md` |
| Pricing / revenue assumptions (unvalidated) | `COMMERCIAL_READINESS.md` §4 |
| Customers, orders, revenue, wishlists | **MISSING** — none exist (no sales, no store page, no community) |
| Publisher / platform contracts | **MISSING** (none) |
| Market research / competitor analysis | **MISSING** (no document; `GAME_DESIGN.md` only states anti-goals) |

## 8. Financial

| Item | Where / state |
|---|---|
| Financial statements / P&L / bank records | **MISSING** (no entity; actual infra spend $0 — local only) |
| Budgets / cash-flow forecasts | Planning skeleton only: `COMMERCIAL_READINESS.md` §5 (placeholder ranges, not quotes) |
| Vendor contracts / invoices | **MISSING** (none) |

## 9. Team

| Item | Where / state |
|---|---|
| Owner / founder | Krishna Puri (GitHub `humoge7502`) — sole human contributor |
| Team roster & roles | `AGENTS.md`, `.claude/agents/` (28 AI specialist role definitions used as working guidance) |
| Employment / contractor agreements | **MISSING** |
| CVs / bios | **MISSING** |

## 10. Compliance

| Item | Where / state |
|---|---|
| Security documentation | `SECURITY.md`, `SECURITY_REPORT.md` |
| Privacy policy / EULA / ToS | **MISSING** (no public build; dev accounts only) |
| Data-protection register (what player data is stored) | Partly documented in `SECURITY.md` (Nakama account + character/world documents in Postgres); no formal privacy notice |
| Third-party licence register | `IP_REGISTER.md` §3, `ASSET_LICENCES.md` |
| AI-tool usage disclosure | `IP_REGISTER.md` §2 |

## 11. Contracts

| Item | Where / state |
|---|---|
| Engine licence | Epic Games EULA (UE 5.7.4 installed via Epic Launcher) — **no signed document in repo** |
| Platform / distribution agreements | **MISSING** |
| Contractor / outsource agreements | **MISSING** |
| Third-party service accounts | Local Docker only (dev); no paid services |

## 12. Transaction materials

| Item | Where / state |
|---|---|
| Pitch deck / executive summary | **MISSING** |
| Milestone evidence pack | This repo: `CURRENT_STATUS.md`, `CHANGELOG.md`, `Documentation/AUDITS/` |
| Technical diligence walkthrough | `BUILD_AND_RUN.md` §1-8, `ARCHITECTURE.md` |
| Risk register | `Documentation/RISK_REGISTER.md` |
| Open-source / licence findings | `IP_REGISTER.md` §3-§4 |

## Summary — readiness by category

| Category | Exists | Missing |
|---|---|---|
| Corporate / shareholders / cap table | No | entity, cap table, agreements |
| IP | Registers started, provenance strong (procedural, in-repo) | trademark, assignments, AI-terms review |
| Technology | Strong (code, tests, evidence, scripts) | C++ CI runner, clean-machine test, off-host backup |
| Product | Slice + docs + 20 QA shots | production art/animation, content volume |
| Commercial / Financial | Honest ledger + assumption skeleton | customers, revenue, budgets with real numbers |
| Compliance / Contracts | Security & licence registers | EULA/privacy, entity, platform agreements |
| Transaction materials | Risk register + evidence trail | deck, executive summary |
