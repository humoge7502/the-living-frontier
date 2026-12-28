# 2026-12-28 - second world event: Salvage Rush (harvest credits x2) and event rotation

## What was added

- `ALFWorldEventDirector` now runs two alternating events instead of one:
  **Aether Bloom** (ferrite harvest yield x2) and **Salvage Rush** (harvest credits x2).
  The new replicated boolean `bSalvageRushActive` (+ `OnRep_Salvage`) follows the same pattern as
  `bBloomActive`; the two flags alternate every `NextBloomIntervalSeconds` (150 s default).
- `ALFResourceNode::Harvest` doubles `CreditBountyPerHarvest` while Salvage Rush is active (same
  server-side gate as the Bloom yield multiplier, logged as
  `LF WorldEvent: Salvage Rush doubled the harvest credits at <node> to <n>`).
- `ULFGameHUDWidget` shows `WORLD EVENT: Salvage Rush - Harvest credits x2` in the event line.
- Test hooks: `-lfeventinterval=<s>` (gap between events), `-lfeventstart=1` (first event is
  Salvage Rush). `-lfeventdelay=<s>` already existed.

## Evidence (standalone listen server, -nullrhi, -lfautotest)

Rotation run (`-lfeventdelay=2 -lfeventinterval=5`, 75 s):

```
LF WorldEvent: first bloom delay overridden to 2.0s by the command line.
LF WorldEvent: event interval overridden to 5.0s by the command line.
LF WorldEvent: Aether Bloom begins - ferrite yield x2 for 45s.
LF WorldEvent: Aether Bloom doubled the ferrite yield at LFResourceNode_2147482194 to 2.
LF WorldEvent: Aether Bloom ended - ferrite yield back to x1.
LF WorldEvent: Salvage Rush begins - harvest credits x2 for 45s.
```

Salvage credit-doubling run (`-lfeventstart=1 -lfeventdelay=2`, 30 s):

```
LF WorldEvent: Salvage Rush begins - harvest credits x2 for 45s.
LF WorldEvent: Salvage Rush doubled the harvest credits at LFResourceNode_2147482194 to 10.
```

(Harvest credit bounty is 5; during Salvage Rush it was 10.)

## Regression

- Standard 2-client harness, 100 s: **24/24 gates PASS**
  (`Documentation/AUDITS/2026-12-28-salvage-rush-event.md`). The default 100 s run only reaches
  the Aether Bloom (first bloom 45 s, duration 45 s); the rotation and the credit doubling are
  evidenced by the two standalone runs above, not by a harness gate.

## Limits

- The world-event schedule is still in-memory (restarts on every load); it is not persisted.
- Only harvest yield / credits are affected; no visual or audio change for the events.