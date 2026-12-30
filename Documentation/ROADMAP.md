# ROADMAP — THE LIVING FRONTIER

**This file is an index.** The canonical roadmap is
[`PRODUCTION_ROADMAP.md`](PRODUCTION_ROADMAP.md); what is actually finished and verified is tracked
in [`TASK_REGISTRY.md`](TASK_REGISTRY.md), with release gates in
[`RELEASE_CHECKLIST.md`](RELEASE_CHECKLIST.md).

## Phase status (2026-12-30, truthful)

| Phase | Summary | Status |
|---|---|---|
| 0 Foundation | git + LFS, UE 5.7 project with 8 modules, backend compose (Nakama + Postgres), docs, ADRs 0001-0003, CI (backend jobs validated locally; Unreal job disabled — needs a self-hosted runner), build/harness/packaging scripts | Done (CI C++ job not runnable here) |
| 1 Player experience | move/sprint/jump, interact (E), gather, Fuel-less resource nodes with depletion + respawn, Survey Scanner + Field Medkit crafting, inventory, HUD, objectives, discovery (scan/journal/archive), Aether Beacon respawn anchor, supply kiosks, stamina, health regen | Verified in the Landing Basin slice; art/animation still placeholder-grade (KI-011) |
| 2 Multiplayer | server-authoritative listen-server host, replicated actors, Server* RPCs with server re-validation, 27-gate 2-client harness, 2/5/10/15-client scaling runs, reconnect/world-restart scripts, Nakama auth + persistence | Verified (listen server; dedicated Server target blocked — KI-007) |
| 3 Persistent world | character docs (seq/idempotency/economyRevision), world document (structures, settlements, world-event schedule), chat archive, market listings | Verified (single region; no multi-zone partitioning) |
| 4 Planetary world | Landing Basin region (9 authored discovery sites, seeded scenery, day cycle, world event director) | Partial — one region, blockout-to-stylized art transition in progress |
| 5 Creatures / ecology | grazer herd (wander/feed/sleep/flee/regroup/herd alarm), predator (patrol/chase/feed/sleep), predation + respawn | Verified via runtime logs/harness; no animation hooks |
| 6 Settlement building | habitat + Aether Beacon placement, cost, ownership, demolish + half refund, persistence, territory registry | Partial — no storage/power/processing/members |
| 7 Economy | credits, harvest bounty, kiosk sinks, two-party trade escrow, **Frontier Exchange market backend (2026-12-30)**, economyRevision guard, audit log | Core verified; market has no in-game UI yet |
| 8 Missions / narrative | 7-contract Frontier Contracts chain, discovery lore, survey completion bonus, settlement founding announcements | Verified (server-side completion, persisted) |
| 9 Social | global chat relay + archive + local mute + `/tell` private messages + `/reply` + PM HUD toast, trade panel, social panel, **Frontier Guilds backend (2026-12-30: create/join/leave/kick/info/list, cap 16)** | Partial — guilds backend only (no UI); no party system, friends list, guild chat channel or moderation UI |
| 10 Combat | predator attacks, damage, health regen, medkit, respawn | Minimal (survival-loop combat only) |
| 11 World events | Aether Bloom / Salvage Rush rotation, persisted schedule, chat announcements, HUD countdown | Verified |
| 12-14 Visual quality / animation / audio | Blender-authored meshes + synthesized audio, imported + cooked; visual lighting/texture pass in flight | **In progress — the weakest gate (KI-011)** |
| 15 UI/UX | all-C++ UMG: main menu (account/pilot), HUD, inventory, crafting, map, social, character sheet, settlement, mission, settings (quality, HUD scale, look sensitivity, sound volume, rebindable panel keys), trade | Verified by probes/automation; visual polish pending |
| 16-18 MMO scale / security / performance | load probes, security ACL + authorization probe, perf instrumentation, soak test (5 min) | Partial — see `PERFORMANCE_REPORT.md`, `SECURITY_REPORT.md` |
| 19-20 QA / CI-CD | 27-gate harness, backend suites, automation tests, soak, packaging script, CI backend jobs | Partial — no clean-machine install test, C++ CI not run |
| 21-23 Live ops / PC release / other platforms | operations doc, backup/restore procedure, packaged candidate | PC Development candidate only; no installer; other platforms not claimed |

## Next priorities (in order)

1. Finish the art/lighting/texture pass and refresh the visual QA screenshots (KI-011).
2. In-game Frontier Exchange market panel + client RPC wiring (backend is done and tested).
3. Refresh `Dist/Windows` after the art pass; packaged verification.
4. Real-renderer stability check for KI-031; clean-machine install test; backup/restore drill.
5. Social depth (parties/guilds/moderation UI) and settlement depth (storage/power/permissions).
