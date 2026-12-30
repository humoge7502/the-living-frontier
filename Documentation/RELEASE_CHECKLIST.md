# RELEASE CHECKLIST — THE LIVING FRONTIER

**Current verdict: NOT RELEASE-READY.** This is a single-region (Landing Basin) vertical slice at mixed/blockout
art fidelity with verified multiplayer authority, persistence, trade integrity, missions, world events and a text-driven
C++ UMG interface. The checklist below maps the definition-of-finished-game requirements to evidence and to what is open.

## Definition of finished game — status at 2026-12-28

| # | Requirement | Status | Evidence / gap |
|---|---|---|---|
| 1 | Playable startup → meaningful loop | **Partially verified** | Main menu sign-in/pilot select, gather (E), scan (F), craft Survey Scanner, build/demolish (B/X), objectives, missions, trade, chat, world events; verified by 2-client harness (26 gates). |
| 2 | Production-quality art/presentation | **NOT MET** | Player is an engine cube, creatures/structures mostly blockout primitives (KI-011); no animation, placeholder audio. |
| 3 | Explore, interact, gather, craft, progress, objectives | **Verified in slice** | Harness probes + server authority checks (19 passed / 0 failed on the current 2-client run: checks 1-9, 11-20; check 3 is client-side and check 10 is deferred); missions smoke suite; world-event rotation; discovery journal. |
| 4 | World and player data persist | **Verified** | Character persistence suites, world persistence + restart audit, economy revision guard, world-event schedule restore. |
| 5 | Multiple real clients / authoritative server | **Verified (listen server)** | current build (exe 10:35:21) after T-179: 2-client 100 s harness 26/26 gates PASS, authority 19/0, discovery A-G 7/0, trade PASS; **15-client 100 s harness 26/26 gates PASS**, 15/15 joined after 42 s, ticks 201-203, authority 19/0, discovery A-G 7/0, trade PASS; KI-042 fixed (trade arm wait raised to 150 s); previous build (exe 03:12:50, T-175/T-178 package): 2-client 100 s harness 26/26 gates PASS, authority 19/0, trade accept/cancel PASS, discovery self-check A-G 7/0, character sheet probe PASS; character sheet STATS prints Contracts completed: N / 7 alongside sites charted; 15-client revalidation on this exe was NOT cleared: run 1 had 15/15 joined (63 s), authority 19/0, discovery A-G 7/0, but the In-game trade check found 0 ready saved players after its 20 s retry window and 7 gates chained off; run 2 invalid because a concurrent cook removed the Saved/Logs tree mid-run; latest verified scaling remains 5/10 on exe 02:08:03 (T-173); previous exe 02:44:58 (T-174) 26/26, HUD scale PASS, HUD next-contract line; previous exe 02:08:03 (T-172/T-173) 2-/5-/10-client 100 s harness runs 26/26, authority 19/0, discovery A-G 7/0 (5/5 after 6 s, 10/10 after 56 s), settlement-founding chat announcement; previous exe 01:47:49 (T-170) 26/26, HUD scale PASS, compass shows nearest own outpost with cardinal bearing/distance; previous exe 01:14:51 (T-169) 26/26, KI-040 fixed: ArmTradeSelfCheck flushes both parties missions before the credit snapshot and pauses mission ticks during the trade check, resumed on every exit; previous exe 23:13:35 (T-167) 26/26 on second run (first run hit KI-040); HUD objectives block now ends with Last contract: <title> (+credits, +XP); previous exe 22:43:59 (T-165) 26/26 + automation 10/10 + backend 6/6; compass shows cardinal bearings for the nearest owned beacon and supply kiosk as well as the uncharted signal; previous exe 22:22:26 (T-162) 26/26, authority 19/0, discovery A-G 7/0, map panel PASS; previous exe 21:12:43 (T-161) 2-/5-/10-client 100 s harness runs 26/26, authority 19/0, discovery A-G 7/0 (5/5 after 8 s, 10/10 after 43 s); Unreal automation **10/10** including the 7-mission Missions.ChainContract; built with -NoUBA; first harness run of this exe was 26/26 but skipped discovery because clients joined after 104 s (second run joined after 10 s and passed A-G); previous exe 20:03:26 (T-159) 26/26 + A-F 6/0; previous exe 13:44:02 run (T-152) 26/26 + A-E 5/0; previous exe 13:22:40 run (T-150) 26/26 + A-D 4/0, plus a manual 50 s-delayed-client run A-D 4/0 (KI-039 fixed by 80 s waits for any fresh client and for a second fresh client); previous exe 12:40:24 runs skipped discovery when clients joined at 45-56 s (KI-039, now fixed); the exe 12:20:50 run (T-148) also holds 26/26 + discovery A-D 4/0; earlier exe 12:02:44 runs: 26/26 with D skipped, and 21/26 with D 4/0 plus the intermittent trade-accept wire probe failure (KI-035); 5-, 10- and 15-client 100 s harness runs passed 26/26 on the earlier exe 07:44:02 build, authority 17/0 (T-123..T-125); earlier 5/10/15-client passes were on older builds (T-087..T-089, authority 11/0 then); 25-client not reached (KI-004). Dedicated server target blocked (KI-007). |
| 6 | Social and multiplayer services | **Partial** | Chat relay (in-memory 8 lines + backend archive WIP), trade escrow, reconnect tested, social panel lists players. No parties/guilds/friends/PMs/moderation. |
| 7 | Secure, transaction-safe economy | **Verified core** | Server-authoritative credits/inventory, idempotency keys, sequence + economyRevision guards (T-074), atomic trade escrow, backend suite 136 checks incl. 13 stale-save checks. No market/vendor sink yet. |
| 8 | Recover from failures without corrupting data | **Partial** | Nakama restart recovery tests pass; no full Postgres restore drill or server crash-recovery automation. |
| 9 | Functional, integration, security, performance testing | **Partial** | 6 backend suites (136 checks), 26-gate multiplayer harness, reconnect/world-restart scripts, security tests. No sustained performance/load report for >10 clients; real-renderer startup crash intermittent (KI-031). |
| 10 | Original sound, animation, VFX, UI, narrative | **Partial** | Synthesized placeholder audio hooks (T-032), text UI, Frontier Contracts mission chain and discovery lore. No animation or real VFX. |
| 11 | PC release build installs, launches, plays | **Partial** | Packaged Windows candidate built and smoke-verified (T-069/T-075 reports; refreshed candidate T-178: exe 03:12:50, pak 10:18:57 - packaged headless authority checks 12-20 pass (18/0 then 19/0), build 4/0, demolish 3/0 (E/F/G, G now passing), discovery 3/0 (A/B/C, D skipped), First Light + Foothold, 13 cooked audio assets incl. S_Music/S_UI/S_GrazerCall/S_PredatorGrowl, account E2E PASS, 5 visual shots); no installer or clean-machine install test. |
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
- [ ] Backup/restore drill performed and recorded.
- [ ] `Documentation/ASSET_LICENCES.md`, required docs set current; KNOWN_ISSUES reviewed.
- [ ] Release notes + version tag + rollback plan; no production deploy without owner approval.

## Known blockers / caveats

- KI-007 dedicated server (launcher engine lacks Win64 Server platform).
- KI-011 placeholder art, no animation; synthesized audio not audibly verified.
- KI-031 intermittent startup access violation in dxilconv.dll with the real renderer.
- KI-028 chat is a single global channel; archive persistence was being added separately.
- Remote publishing not performed: no GitHub remote / credentials are configured; nothing has been pushed.

## Rollback

Keep the previous packaged candidate and a database dump per candidate; to roll back, stop the game server, restore the
database dump from the previous candidate, deploy the previous `Dist/Windows` build, and record the rollback in CHANGELOG.md.
