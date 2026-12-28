# 2026-12-28 - Creature feeding/sleeping cycle (Phase 5 wildlife behaviour)

## Why

The wildlife could only wander, flee and chase. Phase 5 asks for feeding, sleeping and a readable
daily rhythm; a predator that kills and instantly hunts again, and grazers that never stop to eat,
read as moving props rather than an ecosystem. This adds the missing behavioural states, still
server-side and still without new network traffic.

## What changed (`Game/Source/LFAI`)

`ALFCreature`'s state machine gained two states and a full activity cycle:

- `Feed` - grazer: stops at a grazing spot (reached wander target, or a wander leg that ran too
  long) and eats for a randomised dwell. Predator: after a successful kill, turns to the carcass
  and feeds instead of immediately re-hunting.
- `Sleep` - rests for a randomised dwell after feeding (grazer) or after a completed patrol
  (predator). A player inside the sense radius wakes a sleeping predator and it chases; grazers
  wake into `Flee` as before, since threat checks run ahead of every state.

Cycle: `Idle -> Wander -> Feed -> Sleep -> Wander ...`, with `Flee` / `Chase` overriding at any
point. Entering `Feed`/`Sleep` rolls a dwell time of 7 s / 10 s +/-25 % (new `FeedSeconds`,
`SleepSeconds`, `MaxWanderSeconds` tunables), via a single `EnterState()` helper that resets the
state timer only on real transitions (so repeated calls cannot reroll the dwell). Wander targets
come from a small `RandomHomePoint()` helper, replacing two duplicated inline expressions. Every
transition still logs `LF Ecology: <actor> <From> -> <To> (nearest player <pawn>)`.

Deliberately unchanged: states are server-only simulation detail (movement still replicates,
no new replicated properties); the lunge/damage, predation hide/respawn and flee radii are
untouched.

## Verification (executed 2026-12-28)

1. **Build** (via the new `Tools/build-tools/build.ps1`): `LivingFrontierEditor` `Result: Succeeded`
   33.50 s; `LivingFrontier` `Result: Succeeded` (up to date) 1.20 s. (An earlier attempt failed on
   another agent's in-progress `LFCharacterSheetWidget.cpp`, not on these files; the retry after
   their fix was green.)
2. **Standalone headless listen server** (`-lfautotest -nullrhi`, no clients, `.git\r94_eco.log`):
   port 7777 bound, `LF position guard self-check: PASS`, authority self-check 10/0 then 11/0,
   **14 Feed/Sleep transitions** in ~75 s, including
   `LFGrazer_2147482156 Wander -> Feed`, `LFGrazer_2147482156 Feed -> Sleep`,
   `LFGrazer_2147482156 Sleep -> Wander`, `LFPredator_2147482153 Chase -> Feed`,
   `LFPredator_2147482153 Feed -> Wander`, `LFPredator_2147482153 Wander -> Sleep`.
   A predation event was observed in the same run
   (`LFGrazer_2147482158 was caught by a predator ... respawning in 45s`), so `Chase -> Feed`
   reflects a real kill, not a target retreat. No `Error:`/`Fatal`/`ensure` lines.
3. **2-client 100 s harness** (`.git/harness_r94.md`): **26 gates PASS, 0 FAIL** - including
   both clients joined, authority 11/0, inventory write refusals 2/2, demolish/trade/chat/sprint
   wire probes, all panel probes, HUD scale, mission panel and the world-event chat announcement.
   Server log for that run contains **49 `LF Ecology:` transitions**, with grazers feeding and
   sleeping and the predator `Chase -> Feed` after the kill; e.g.
   `LFGrazer_2147482156 Feed -> Flee` shows a sleeping/feeding animal correctly interrupting the
   cycle when a player came close.

## Limits / follow-ups

- States are not replicated, so clients get no sleep/graze animation state; when real creature
  animation lands, the state should be mirrored (a small replicated enum) and drive the animation
  blueprint. Today the visible effect is that creatures stop moving while feeding/sleeping.
- Not day-night or weather driven: the cycle is activity-based. The world-event director now has a
  replicated clock (T-092) that could later gate `Sleep`, but no coupling was added here.
- Pack/territorial behaviour, reproduction and population management remain unimplemented.
- No automated unit test for the state machine: evidence is runtime transition logs plus the
  26-gate harness, not a deterministic frame-level test. The randomised dwell times mean exact
  transition counts vary between runs.
- A `-lfautotest` standalone run still performs its usual self-checks; the ecology evidence above
  is a by-product of a normal server session, not a dedicated ecology test.
