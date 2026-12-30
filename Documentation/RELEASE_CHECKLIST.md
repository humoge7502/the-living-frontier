# RELEASE CHECKLIST — THE LIVING FRONTIER

**Current verdict: NOT RELEASE-READY.** This is a single-region (Landing Basin) vertical slice at early
stylized-prototype art fidelity (atmosphere, terrain and ground material landed 2026-12-30; props, animation
and audio are still placeholder-grade) with verified multiplayer authority, persistence, trade integrity,
missions, world events and a text-driven C++ UMG interface. The checklist below maps the
definition-of-finished-game requirements to evidence and to what is open.

## Definition of finished game — status at 2026-12-28

| # | Requirement | Status | Evidence / gap |
|---|---|---|---|
| 1 | Playable startup → meaningful loop | **Partially verified** | Main menu sign-in/pilot select, gather (E), scan (F), craft Survey Scanner, build/demolish (B/X), objectives, missions, trade, chat, world events; verified by 2-client harness (27 gates); 15-client 27/27 on exe 13:59:24 (T-196), packaged 2-client 27/27 (T-200). |
| 2 | Production-quality art/presentation | **NOT MET (improved 2026-12-30, T-195)** | Environment foundation landed: SkyAtmosphere + RealTimeCapture skylight + volumetric fog + post-process, 960 m crater-basin terrain heightfield (complex collision), tiled regolith albedo/normal textures + M_Terrain, grounded bench/kiosks, authored meshes for player/creatures/tree/rock/ferrite/workbench. Still low-poly stylized prototype: lollipop trees, box kiosks, no clouds/animation, texture stretch on rim slopes (KI-011, KI-043); not production art. |
| 3 | Explore, interact, gather, craft, progress, objectives | **Verified in slice** | Harness probes + server authority checks (19 passed / 0 failed on the current 2-client run: checks 1-9, 11-20; check 3 is client-side and check 10 is deferred); missions smoke suite; world-event rotation; discovery journal. |
| 4 | World and player data persist | **Verified** | Character persistence suites, world persistence + restart audit, economy revision guard, world-event schedule restore. |
| 5 | Multiple real clients / authoritative server | **Verified (listen server; latest passing 15-client harness exe 13:59:24)** | dev exe 13:59:24: 15-client 100 s harness **27/27**, 15/15 joined after 56 s, ticks 270-271, authority **19/0**, discovery **A-G 7/0**, private-message wire PASS (T-196); 2-client 27/27 (T-194). **Packaged Dist exe 13:59:24 / cooked build: 2-client 100 s harness 27/27** (T-200), 2/2 joined, ticks 119/119, authority 19/0, trade/chat/private-message wire gates PASS. Full Unreal automation **13/13** on exe 13:59:24 (T-198). Latest 5-/10-client T-173 exe 02:08:03: 26/26. Not asserted: >15 clients (KI-004), dedicated-server target (KI-007). |
| 6 | Social and multiplayer services | **Partial** | Chat relay (in-memory 8 lines + backend archive WIP), trade escrow, reconnect tested, social panel lists players; private messages `/tell` + `/reply` with HUD toast, client-local chat mute (/mute T-100), backend chat archive moderation (`lf_chat_delete` T-102), Frontier Exchange market RPCs (T-181) and Frontier Guilds backend (T-197B, no in-game guild UI yet). No parties, friends, voice or full moderation tooling (KI-028). |
| 7 | Secure, transaction-safe economy | **Verified core** | Server-authoritative credits/inventory, idempotency keys, sequence + economyRevision guards (T-074), atomic trade escrow, backend suite 136 checks incl. 13 stale-save checks. No market/vendor sink yet. |
| 8 | Recover from failures without corrupting data | **Partial** | Nakama restart recovery tests pass; same-host **backup/restore drill** (T-188: dump -> fresh DB 0 errors, counts+md5 identical, throwaway Nakama served the restored world/market) and `lf_health` v7; no off-host/DR restore and no automated server crash-recovery test. |
| 9 | Functional, integration, security, performance testing | **Partial** | 8 backend suites (264 checks; fresh-stack --world 11 suites/323 checks per T-198B), 27-gate multiplayer harness (2-client and 15-client 27/27, packaged 2-client 27/27), reconnect/world-restart scripts, security tests. No sustained performance/load report for >15 clients (25-client KI-004); real-renderer startup crash intermittent (KI-031). |
| 10 | Original sound, animation, VFX, UI, narrative | **Partial** | Synthesized placeholder audio hooks (T-032), text UI that now actually renders (T-212: all 12 UMG widgets were invisible — tree built before `RebuildWidget`; all 12 widgets + main menu screenshot-verified in `LFQA_06..17` on exe 19:53:34 (T-217), HUD text now outlined and legend split so it no longer clips), Frontier Contracts mission chain and discovery lore. No animation or real VFX. |
| 11 | PC release build installs, launches, plays | **Partial** | Packaged Windows candidate refreshed **T-214**: exe 17:08:54, pak 17:39 (first package with the T-212 UI render fix + art pass), exe SHA-256 `c67fc6abb114ef5290a779da83adffce74a6f5832b411ad5b9bf50ae7068c38f` = dev exe; packaged `-lfaccounttest` PASS, `-lfvisualqa` 7 shots (06 HUD, 07 inventory panel), `-lfautotest` headless 0 Fatal/Ensure, world restored 9 structures / 9 settlements seq 2456, authority 19/0, build 4/0, demolish 3/0, discovery 3/0 (A-C, D skipped). Earlier candidate (T-199/T-200/T-202, exe 13:59:24): packaged 2-client 100 s harness 27/27 PASS and clean-path copy test PASS; 2-client harness **not rerun** on the T-214 package. No installer or clean-machine install test. |
| 12 | Additional platforms marked only after validation | **Not claimed** | PC only. See PLATFORM_SUPPORT.md. |
| 13 | Docs, licences, deployment, backups, release artifacts | **Partial** | Docs set being completed (ACCESSIBILITY, PLATFORM_SUPPORT, OPERATIONS, RELEASE_CHECKLIST, CHARACTER_BIBLE, CREATURE_BIBLE added 2026-12-28); ASSET_LICENCES exists; no release artifact tag/remote. |
| 14 | Limitations explicitly documented | **Met** | KNOWN_ISSUES.md (open/resolved), CHANGELOG.md, CURRENT_STATUS.md. |

## Release-candidate checklist (to complete before tagging)

- [ ] Win64 Development build compiles cleanly on a fresh checkout.
- [ ] `node Tests/run_backend_suites.mjs` — all suites PASS.
- [ ] 2-client harness 100 s — every gate PASS; no unexpected `Save rejected`/`economy_conflict` beyond the designed reload path.
- [ ] 5-client (and higher as hardware allows) harness regression PASS.
- [ ] Packaged `Dist/Windows` build launches, connects to the backend, and plays the loop.
- [ ] Install test on a clean machine.
- [ ] Dedicated-server target built (blocked: KI-007 engine platform) or explicitly waived.
- [ ] Art/audio/animation replacement for placeholders completed (KI-011).
- [ ] Real-renderer stability confirmed over repeated launches (KI-031).
- [x] Backup/restore drill performed and recorded — same-host drill 2026-12-30 (`Documentation/AUDITS/2026-12-30-backup-restore-drill.md`): dump -> fresh DB restore 0 errors, counts + document md5 identical, throwaway Nakama served the restored world/market. Off-host backup copy and clean-machine restore still open.
- [ ] `Documentation/ASSET_LICENCES.md`, required docs set current; KNOWN_ISSUES reviewed.
- [ ] Release notes + version tag + rollback plan; no production deploy without owner approval.

## Known blockers / caveats

- KI-007 dedicated server (launcher engine lacks Win64 Server platform).
- KI-011 placeholder art, no animation; synthesized audio not audibly verified.
- KI-031 intermittent startup access violation in dxilconv.dll with the real renderer.
- KI-028 chat is a single global channel; archive persistence was being added separately.
- Remote publishing not performed: a git remote `origin` exists (github.com/humoge7502/the-living-frontier) but the branch is ahead of it and nothing has been pushed; no publish without owner approval.

## Rollback

Keep the previous packaged candidate and a database dump per candidate; to roll back, stop the game server, restore the
database dump from the previous candidate, deploy the previous `Dist/Windows` build, and record the rollback in CHANGELOG.md.
