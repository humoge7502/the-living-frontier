# Deep Survey contract (T-252) — 2026-12-31

The Frontier Contracts chain had seven contracts ending `The Long Survey` (survey 5 + level 5)
→ `Beacon of Hope` → `The Whole Basin` (all 12 sites). With 12 authored discovery sites now in
the basin (T-250), a middle step was added:

| | |
|---|---|
| Id | `mission_deep_survey` |
| Title | Deep Survey |
| Objective | Survey 8 discovery sites |
| Prerequisite | `mission_long_survey` |
| Reward | 130 credits / 220 XP |
| Predicate | `GetDiscoveryCount() >= 8` (replicated state, no new input) |

`mission_beacon_of_hope`'s prerequisite moved from `mission_long_survey` to
`mission_deep_survey`, so the chain is now eight strictly ordered contracts ending
`mission_whole_basin` (the chain-contract automation test enforces "each prerequisite is the
previous id" and "ends with The Whole Basin").

`LFAutoTestReporter` discovery checks F (The Whole Basin completion) and G (Beacon of Hope
completion) pre-complete the prerequisite missions on a probe character; both lists gained
`mission_deep_survey` so check G's Beacon contract still has its prerequisite satisfied.

## Verified (exe 18:46:58)

- Build Both OK (the build also carries an in-flight HUD edit by the concurrent agent plus a
  one-line compile fix to it in the working tree — `SetShadowColorAndOpacity` takes FLinearColor,
  not FSlateColor; that file is not part of this commit).
- Unreal automation **15/15 Success**, exit 0 (`.git/automation_deep.log`) — including
  `LivingFrontier.Missions.ChainContract` on the eight-contract chain.
- 2-client 100 s harness (`.git/harness_deep.md`): discovery self-check **7 passed, 0 failed** —
  `discovery check F pass - The Whole Basin completed ...`, `discovery check G pass - Beacon of
  Hope completed ... paying 120 ...`; so both updated prerequisite lists work. **The run was
  20/30 gates**: see below.

## Harness 20/30 is the concurrent art cook, not this change

During the run the other agent's in-flight art cook landed in `Game/Saved/Cooked/Windows`
(cooked 18:39): new meshes `M_Tree_Bark`, `M_Shrub_Frond`, `M_Spire_Frond`, `M_Tree_Canopy`,
`M_Vendor_Body`, a rebuilt `LandingBasin.umap`. Against that cook the server log shows:

- the client pawn depenetrated to **Z = 70,098** at spawn (`LF recovered pawn ... from
  out-of-world position V(Z=70098.35) -> V(Z=150.00)`, repeated) — the KI-024 signature of an
  oversized mesh collider at the spawn;
- `LF ServerInteract: pawn ... at V(X=-9037.67, Y=-5392.00, Z=170.00) resolved target
  'StaticMeshActor_1' (StaticMeshActor)` — the client probe's trace at the ferrite node now hits
  a scenery collider instead of the resource node, so `RPC probe FAILED - probe armed but no
  harvest arrived` and the eight chained gates (demolish, trade, trade/chat/PM/sprint wires,
  chat refusals) never ran.

Recorded as **KI-052** (art pass in flight). Last clean 30/30 was on the previous cook (exe
15:59:30, `.git/harness_sites.md`). Nothing in T-252 touches collisions, probes or the HUD.

## Limits

- Runtime completion of Deep Survey itself is only covered indirectly: the predicate is the same
  `GetDiscoveryCount()` the other survey contracts use (check E proves the journal count goes
  0 → 1 and the 12-site total is dynamic); no dedicated probe completes Deep Survey by scanning
  8 sites.
- Docs counts updated (8 contracts) in ROADMAP / COMMERCIAL_READINESS / RISK_REGISTER.
