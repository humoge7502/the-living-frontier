# 2026-12-29 - Sound volume setting and the missing build sound

## Why

- The synthesized audio set has six assets (`S_Ambience`, `S_Build`, `S_Denied`,
  `S_DiscoveryChime`, `S_Harvest`, `S_ScanPing`), but `S_Build` was referenced nowhere: building
  a structure gave no audible feedback even though every other action had a sound.
- There was no audio volume option (Phase 15 asks for audio sliders / accessibility settings).
  `S_Ambience` always looped at 0.35 and all one-shot sounds played at full volume.

## What changed

**`FLFClientSettings`** (`LFClientSettings.h/.cpp`) gained a `SfxVolume` setting:

- Constants: `MinSfxVolume = 0`, `MaxSfxVolume = 1`, `DefaultSfxVolume = 1`,
  `LowSfxVolume = 0.35`.
- `ClampSfxVolume` (0..1, NaN -> 1.0), `DescribeSfxVolume` ("Muted" for 0, otherwise "N%"),
  `GetSfxVolume` / `SetSfxVolume` (store `[LFAudio] SfxVolume` in `GGameUserSettingsIni`; `Set`
  clamps and flushes).

**`LFGameHUDWidget`**:

- Loads `S_Build` (`BuildSound`) next to the other sounds.
- New **build tick** in `NativeTick` mirroring the harvest tick: when the replicated
  `GetStructuresBuilt()` count rises, `PlaySound2D(BuildSound, SfxVolume)` plays - on the host
  and every client (the server-only build path would leave clients silent). Tracked by the new
  `StructuresBuiltSeen` (-1 until the first tick, so a restored count is never treated as a
  build).
- Harvest sound, discovery chime and the ambience spawn volume (0.35) are scaled by
  `GetSfxVolume()`; one-shot sounds are skipped when the volume is 0.
- New `ApplySfxVolumeNow()` re-applies the stored volume to the looping ambience
  (`AmbienceComponent->SetVolumeMultiplier(0.35f * SfxVolume)`) so a change is heard immediately.

**`LivingFrontierCharacter`**: `DeniedSound` (two scan-denial paths) and `ScanPingSound` play at
`GetSfxVolume()` and are skipped when muted.

**`LFSettingsWidget`**: new **SOUND VOLUME** section with a `Current sound volume: …` label and
`Sound: Off`, `Sound: Low (35%)`, `Sound: Full (100%)` buttons; the label refreshes on open and
after a click; a preset is stored and `ApplySfxVolumeNow()` is called on the HUD so the ambience
changes at once.

**`LFClientSettingsTest.cpp`**: the `LivingFrontier.Client.LookSensitivity` test now also checks
sound-volume clamping (low/high/NaN), labels (`Muted`, `35%`, `100%`) and a save/read round trip
that restores the original value.

## Verification (executed 2026-12-29)

1. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 99.50 s,
   Game `Result: Succeeded` 66.21 s (exe 02:51:22).
2. **Automation** (`.git/automation_r108.log`): `Found 7 automation tests` -> **7 Success / 0
   Fail** (the Client test covers the new SFX checks).
3. **2-client 100 s harness** (`.git/harness_r108.md`): **26 gates PASS / 0 FAIL** - both
   clients joined, authority checks, trade + wire probes, chat + validation, all panel probes,
   `Settings panel (Escape open/close)` PASS, `HUD scale accessibility` PASS, world-event chat
   announcement. (Run on the exe built at 02:51:22, which also included the other agent's
   in-flight T-113 kiosk work; the tree was clean of my files' other hunks.)

## Limits / notes

- There is no sound for crafting, medkit use, damage, footsteps, creatures or UI clicks; this
  round only hooks the existing `S_Build` asset and scales the six existing sounds.
- Volume applies to the local client's sounds only (2D `PlaySound2D` / ambience), not to any
  replicated or server-side sound; there is no separate music/voice slider and no device output
  selection (only the three presets Off / 35% / 100%, no slider).
- `SfxVolume` affects the looping ambience immediately when changed through the settings panel
  (`ApplySfxVolumeNow`), but sounds that started before the change keep their old volume.
- The volume setting is stored per install in `GameUserSettings.ini`, not synced to the account;
  `-nosound` test runs cannot hear anything (the hook was verified by build + automation of the
  pure helpers and the 26-gate harness, not by listening).
- The build sound relies on the replicated structure count; a structure restored from the world
  document at load or removed by demolition does not play the sound (only a rise after the first
  observed tick does).
