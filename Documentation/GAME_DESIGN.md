# GAME DESIGN — THE LIVING FRONTIER (working title)

Original IP. Persistent-world sci-fi exploration, survival, civilization building, co-op adventure.
Differentiator: **a world that remembers** — collective player action persistently reshapes regions.

## Pillars (in priority order)
1. **First 10 minutes must be breathtaking and fun** — exploration + one meaningful interaction before any menus/economy.
2. Cooperation ≥ combat. PvE first; no PvP until economy/server authority are proven.
3. Player-built settlements & organizations are the long-term retention engine.
4. Every region can diverge: different communities → different civilizations.

## Core loop
EXPLORE → INVESTIGATE (anomalies/lore/research) → GATHER & CRAFT → BUILD (settlements/infra) →
COOPERATE (orgs, trade, expeditions) → TRANSFORM (ecology/resources/world state) → new opportunities.

## Phase 1 vertical slice (first playable — single region, PC)
- One exceptionally detailed region (not a continent). Third-person controller, camera, sprint/climb basics.
- Exploration: discovery points, one ancient structure, mapping.
- One creature (herbivore wanderer) + one threat (ambush predator) with readable behaviours.
- One interactive system done properly: gather → craft tool → use it (e.g. survey scanner).
- Dynamic time-of-day + one weather transition; spatial environmental audio.
- Objective structure: arrive → survey anomaly → discover structure → first settlement beacon.
Exit criteria: looks extraordinary for its size, moves well, 60 FPS on reference hardware (see PERFORMANCE.md), playable end-to-end.

## Systems (build order; each independently testable)
Movement/interaction → exploration → environment simulation (weather/ecology/resources) →
inventory/crafting (server-validated remotely later) → construction/settlements →
creature AI → non-lethal-then-lethal combat (PvE) → progression/research →
missions/world events → trading/player orgs → social (party/guild/chat).

## Initial targets (targets, NOT capacity claims)
50–100 players/zone *subject to profiling* · server-authoritative · persistent settlements ·
player-driven crafting/trading · parties/guilds/chat/orgs · Windows PC first.

## Anti-goals
No GTA/fantasy/BR clone · no empty giant map over a polished small one · no client-authoritative
economy · no feature without a playable loop around it · no copied assets/lore/mechanics from existing games.
