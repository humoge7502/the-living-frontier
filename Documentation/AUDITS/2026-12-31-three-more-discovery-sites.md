# Three more authored discovery sites (T-250) — 2026-12-31

`LFBlockoutGenerator.cpp` `SiteSeeds[]` had nine authored sites. Three more were added in the
same voice and inside the basin flat zone (r <= 205 m, `Z = 110` spawn as before):

| Id | Name | Bearing / radius | Lore (authored) |
|---|---|---|---|
| `Site_Ember_Causeway` | Ember Causeway | 0° / 12200 cm | "A causeway of fitted stone runs arrow-straight for sixty paces, then stops mid-basin as if the ground it crossed had been removed. Its joints still hold a faint warmth no survey has explained." |
| `Site_Lantern_Grove` | Lantern Grove | 320° / 6500 cm | "The trees here carry pale nodules that brighten as dusk falls. A cut nodule keeps glowing for days, and the grazers will not graze beneath these boughs at all." |
| `Site_Tidefall_Grotto` | Tidefall Grotto | 170° / 19000 cm | "A collapsed sinkhole that breathes cool air. On the far wall fossil ripples mark a shoreline where there has been no standing water for an age." |

No new ids collide with the existing nine, and the nearest existing site to each new one is
>= 6.4 km away. Everything that counts sites is dynamic: the HUD/character sheet/map totals use
`TActorIterator<ALFDiscoverySite>`, the survey completion bonus and `mission_whole_basin` count
the actors, and the discovery self-check's check E fills "all but one" from the live site list,
so no other code changed.

## Verification (exe 15:59:30)

- Build Both OK.
- Unreal automation **15/15 Success**, exit 0 (`.git/automation_sites.log`).
- 2-client 100 s harness **30/30 gates PASS** (`.git/harness_sites.md`), authority 18 passed /
  0 failed. Server log: `12 discovery sites.`, `discovery self-check complete - 7 passed, 0 failed`
  (A-G), and a client completed the survey: `charted every discovery site in the Basin` — i.e.
  the dynamic totals followed the new count; `Ember Causeway` and `Tidefall Grotto` appear in the
  discovery-check log lines.
- HUD `SITES x / 12 charted` follows automatically (same iterator); not re-reviewed by screenshot
  in this cycle.

## Limits

- The three new sites are beacon markers with the same actor visuals as the existing nine; no
  bespoke set-piece geometry was authored for them (same as the rest of the blockout slice).
- Lore is text only (journal/archive/toast); no new mission references the new names.
