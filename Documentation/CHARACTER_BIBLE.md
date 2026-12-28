# CHARACTER BIBLE — THE LIVING FRONTIER

Status: reflects the C++ implementation as of 2026-12-28. The visual character is a placeholder
(engine cube, KI-011); the identity, stats and verbs below are real and verified in code/tests.

## Identity

| Item | Behaviour | Source |
|---|---|---|
| Account | A Nakama email account (sign-in/registration from the main menu; dev bridge for local play). | `ULFAccountSubsystem`, `LFMainMenuWidget` |
| Pilots per account | Up to 8 named pilots; the player selects one in the main menu character combo, or creates one with "Create pilot". | `Backend/nakama/index.js` `MAX_CHARACTERS = 8`, `lf_list_characters` / `lf_create_character` |
| Pilot name | 1–32 characters; names the persisted character document. | backend `MIN_NAME/MAX_NAME` |
| Test identity | Harness clients pass `-lfephemeralidentity` so each test process gets its own `Pilot-<8 hex>` identity; real play uses the persistent pilot. | `ULFPersistenceComponent::MakeCharacterId` |
| Character id | Stable id derived from the player identity (or account pilot id); the key for persistence, trade and settlement ownership. | `ULFPersistenceComponent` |

## Core stats

| Stat | Value / rule | Source |
|---|---|---|
| Health | Base 100, +10 max health for every level above 1; server-owned and replicated. | `BaseMaxHealth = 100`, `HealthPerLevel = 10`, `GetMaxHealth()` |
| Out-of-combat regen | +4 health per second after 8 s without taking damage; capped at max; never while dead. | `HealthRegenDelaySeconds = 8`, `HealthRegenPerSecond = 4` |
| Level-up heal | Each level gained heals 10 health (capped at max). | `AwardXp` |
| Stamina | 100 max, drains 15/s while sprinting, regenerates 10/s when not sprinting; sprint needs a small reserve to start and the server re-checks it. | `MaxStamina = 100`, `StaminaDrainPerSecond = 15`, `StaminaRegenPerSecond = 10` |
| Walk / sprint speed | 600 cm/s walking; 950 cm/s while sprinting. | `WalkSpeed = 600`, `SprintSpeed = 950` |
| Jump | Jump Z velocity 420 cm/s. | character movement setup |
| Death | At 0 health the character respawns at the basin spawn with full health. | `DieAndRespawn` |
| Level / XP | Level 1–200; `TotalXpForLevel(N) = 100 * (N - 1)^2` (level 2 = 100, level 5 = 1,600). | `TotalXpForLevel`, backend bounds `MAX_LEVEL = 200` |
| XP sources | +25 per harvest, +120 per craft; level is persisted with XP. | `ALFResourceNode::XpPerHarvest`, `ALFWorkbench::XpPerCraft` |
| Credits | Server-authoritative balance; +5 per harvest (doubled during Salvage Rush); traded between players; persisted with an `economyRevision` guard. | `ALFResourceNode::CreditBountyPerHarvest`, `lf_trade_*`, `lf_save_character` |

## Inventory and equipment

- **Inventory** is a list of `{ResourceId, Count}` stacks (`FLFInventoryEntry`). The only world resource harvested is
  **FerriteShard** from 26 crystal nodes placed in the basin (seed 1337). Stacks persist through
  `FLFNakamaCharacterDoc.inventory` (max 64 entries server-side) and are restored on login.
- **Field Medkit** (inventory stack id `Medkit`) is the one craftable consumable (2026-12-28): crafted at a
  workbench for **2 × FerriteShard** (max 5 carried); pressing **H** consumes one to heal **40 health** (capped at
  max health; using it at full health consumes nothing). It persists as a normal inventory stack.
- **Survey Scanner** is the one piece of equipment: crafted at the workbench for **3 × FerriteShard** (one-time),
  it extends the interact/scan reach from 3.5 m to **6.5 m**. Shown on the character sheet (K).
- **No other equipment, item durability, storage containers or weapon slots exist yet.** The
  character sheet's EQUIPMENT section lists only the Survey Scanner.

## Verbs (controls)

`WASD` move · mouse look · `Shift` sprint · `Space` jump · `E` interact (harvest node, use workbench, etc.) ·
`F` scan (survey a discovery site) · `B` build a structure at the site in front of the pawn · `X` demolish the
targeted own structure (half the cost is refunded) · `I` inventory · `M` survey map · `C` crafting panel ·
`O` social/players · `K` character sheet · `N` settlement overview · `L` missions · `J` survey archive ·
`H` use a Field Medkit · `Enter` chat · `Esc` settings/close · `Trade` input action opens the trade panel.

## Construction

- Building costs **8 × FerriteShard** (`ALFStructure::CostAmount`), must be within reach of the pawn (server
  re-validates the range; authority self-check 11 proves an out-of-range build is refused and spends nothing),
  and is owned by the builder's character id.
- Dismantling returns half the cost (4 FerriteShard). Settlement permissions are enforced server-side by
  `ALFSettlementRegistry`. Structures and the settlement list persist in the shared world document.

## Progression and objectives

- HUD milestone objectives: *Chart 3 survey sites*, *Build 3 structures*, *Reach level 5* — derived from
  replicated state and shown with `[x]`/`[ ]` ticks.
- Frontier Contracts mission chain (server-authoritative mission state, persisted as `missions` in the
  character document, one-time rewards). Five ordered contracts:
  **First Light** (survey 1 site, +25 cr / +40 XP) -> **Foothold** (build 1 structure, +40 / +60) ->
  **Cartographer's Ledger** (survey 3 sites, +50 / +100) -> **Frontier Steward** (build 3 structures and
  reach level 2, +80 / +150) -> **The Long Survey** (survey 5 sites and reach level 5, +100 / +200).
  The panel (`L`) shows DONE / ACTIVE / LOCKED with live progress for each contract.
- World events: **Aether Bloom** (ferrite yield ×2, 45 s) and **Salvage Rush** (harvest credits ×2, 45 s)
  alternate; the event and its schedule persist across restarts and are announced in chat as `FRONTIER`.

## Presentation (what is NOT there)

- The body is the engine cube placeholder; creatures are primitive/placeholder meshes; there is **no skeletal
  animation, locomotion/combat animation or character cosmetics**. Character customisation is limited to the
  pilot name. See KI-011 in KNOWN_ISSUES.md and ART_BIBLE.md for the production-art plan.
- No voice, dialogue or character-specific narrative beyond discovery lore and the mission chain.

## Design intent (next character work)

1. Replace the cube with an authored rigged pilot model and a locomotion set.
2. Add cosmetic appearance choices at pilot creation (stored per pilot; must not affect stats).
3. Add more equipment slots with real effects (tool tiers, a heal consumable) and surface them on the sheet.
