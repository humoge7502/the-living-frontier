# RISK REGISTER — THE LIVING FRONTIER

Status 2026-12-31. Likelihood/impact are the owner-side judgement (H/M/L). Controls reference
`KNOWN_ISSUES.md` (KI-nnn) and `AUDITS/`. This register is a planning tool, not a legal opinion.

| ID | Risk | Cat. | L | I | Control / mitigation now | Status |
|---|---|---|---|---|---|---|
| R-01 | **No dedicated-server target** — launcher UE 5.7.4 has no Win64 Server platform; co-op runs as a listen-server Game exe (KI-007) | Tech | H | H | Listen server verified at 2/5/10/15 real clients; `LivingFrontierServer.Target.cs` kept ready; unblock needs source-built UE or a server-capable engine build | Open — external blocker; disclosed everywhere |
| R-02 | **Dev machine below UE recommended spec** — 24 GB RAM, RTX 5050 8 GB; UBA link OOM loops; 25-client scaling not reached (KI-004) | Tech / ops | H | M | `-NoUBA` builds, `-MaxParallelActions=2`; scaling evidence capped at 15 clients (honestly stated) | Open — accepted mitigation |
| R-03 | **Art/animation fidelity is the weakest gate** — stylized low-poly prototype, no animation, flat creature materials (KI-011, KI-043, KI-045) | Product | H | H | Fully procedural art pipeline in-repo (textures/meshes/terrain scripts, re-runnable); art pass in flight 2026-12-31 (textures/meshes being reworked); screenshots reviewed every pass | Open — **top product risk** |
| R-04 | Intermittent real-renderer startup crash in `dxilconv.dll` PSO precompile (KI-031, seen once) | Tech | L | H | Not reproduced since; harness runs `-nullrhi`; real-renderer stability soak not done | Open |
| R-05 | **Dev-grade authentication/secrets** — shared dev account password in `.env`, guest name-derived identity bridge, world RPCs served by a dev world account (KI-018 residuals, KI-032) | Security | H | H | Guest bridge is dev-only by design; account path uses real Nakama email+password (bcrypt, per-account storage); `.env` git-ignored | Open — must be replaced before any public server |
| R-06 | **Content volume** — one region (Landing Basin), 12 discovery sites, 7 contracts, 2 structure types; premium price needs much more playtime | Product | H | H | Small polished slice first (ADR-0003); world-state/settlement/economy systems built to extend to regions | Open |
| R-07 | **No legal wrapper** — no company, no trademark clearance (KI-006), no EULA/privacy policy, AI-tool terms unreviewed | Legal | H | M | Register started: `IP_REGISTER.md`; all assets original and regenerable; no third-party art/data | Open — owner action |
| R-08 | **No market validation** — zero players, zero wishlists, no community, no store page, no trailer | Commercial | H | H | Playable slice + 20-shot visual QA exist; nothing published | Open |
| R-09 | **Bus factor / process** — one owner + AI agents, no C++ CI runner, backend CI validated only locally | Ops | M | M | Everything scripted and documented (`BUILD_AND_RUN.md`, `OPERATIONS.md`, 330+ audit reports); backend suites run in CI config (`backend-integration` job) | Open |
| R-10 | **Backup/DR depth** — same-host restore drill only; no off-host backup copy or clean-machine restore (RELEASE_CHECKLIST row 8) | Ops | M | M | Drill script and documented procedure (`OPERATIONS.md`); dump/restore verified same-host 2026-12-30 | Partial |
| R-11 | Accessibility gaps — no controller support, no full key remapping (panel shortcuts only), no localisation, no colour-blind presets (`ACCESSIBILITY.md`) | Compliance / UX | M | M | HUD scale 1.0/1.3, sound volume, look sensitivity, rebindable panel keys, local chat mute, text outline | Partial |
| R-12 | Performance evidence thin — measured on one laptop only; battery vs AC shifts frame time 3-4x (T-241/242/245) | Tech | M | M | Reporter frame-time windows, PERF report; "measure on AC only" rule recorded | Partial |
| R-13 | Scope risk — the master directive's MMO-scale ambitions vs a 1-region slice; building wide before the slice is excellent would dilute quality | Product | M | H | Phase discipline in `PRODUCTION_ROADMAP.md`; priority order in the directive (player enjoyment → visual quality → loop reliability) | Managed |
| R-14 | Economy abuse unknown at scale — market/guild/economy rate limits exist (120/60 s per account, storage-backed); no adversarial load test of the economy endpoints | Security | L | M | `nakama_authorization_probe.mjs` 22 checks, market/trade smoke suites, idempotency + seq + economyRevision guards | Partial |
| R-15 | Packaged candidate lags the tree — `Dist\Windows` is the T-239 build (exe 02:22:39); HUD v2 (T-246..248) and the current art pass are not in it | Release | H | M | `package_windows.ps1` one command; repackage owed after the art pass lands | Open |
| R-16 | Chat/moderation surface is minimal — one global channel, local mute, no reports/bans UI (KI-028) | Product / legal | M | M | Server-side `/mute`, operator `lf_chat_delete`, chat archive; moderation tooling pending | Open |

## Highest-priority risks to retire next

1. **R-03 art fidelity** — the gate that decides whether the game reads as premium; the art pass is the current work front.
2. **R-06 content volume** — decide the paid-release content bar (regions, creatures, contracts) before polishing further.
3. **R-15 packaged lag** — repackage + packaged verification after the art pass.
4. **R-05 / R-07** — owner/legal actions that block any public or sellable build.
