# 2026-12-29 - Two new original sounds (`S_Hurt`, `S_Craft`) and their hooks

## Why

T-114 added a sound-volume setting and finally wired the existing `S_Build` asset, but there was
still no audible feedback for taking damage or for crafting: `S_Hurt` and `S_Craft` did not
exist in `/Game/Audio`. The original-audio pipeline (`Art/Source/generate_audio.py` synthesizes
WAVs with the standard library, `import_audio.py` imports them into `/Game/Audio`) was the
natural place to add them, with no third-party content involved.

## What changed

**`Art/Source/generate_audio.py`**:

- `hurt_thud()` - a dull low sine thump (70 Hz, 0.32 s) mixed with a short low-passed noise
  scrape (0.10 s): reads as damage, not as a UI error.
- `craft_chime()` - two rising notes (G5 783.99 Hz then D6 1174.66 Hz at +0.12 s): a short
  "done" accent, brighter than the denied tick.
- `main()` writes `S_Hurt.wav` and `S_Craft.wav` alongside the original six sounds.

**`Art/Source/import_audio.py`**: `ASSETS` gained `S_Hurt` and `S_Craft`. Also fixed the
post-import verification, which crashed in UE 5.7 with
`Failed to find property 'imported_asset_paths' on 'AssetImportTask'`: it now checks
`unreal.EditorAssetLibrary.does_asset_exist("/Game/Audio/<name>")`, so the script completes
(and still sets `looping` on `S_Ambience`).

**`Docs/Content Audio`**: the WAVs are in `Art/Source/wav/` and the imported SoundWaves in
`Game/Content/Audio/` (`S_Hurt.uasset`, `S_Craft.uasset`; the six existing `.uasset` files were
re-imported with `replace_existing=True` - same source WAVs).

**`LFGameHUDWidget`** (ctor/tick):

- Loads `HurtSound` (`/Game/Audio/S_Hurt.S_Hurt`) and `CraftSound` (`/Game/Audio/S_Craft.S_Craft`).
- **Hurt**: in the existing damage branch of `NativeTick` (where `HealthNow < HealthSeen` sets the
  red flash), `PlaySound2D(HurtSound, SfxVolume)` plays when the volume is above 0.
- **Craft**: a new tick next to the harvest/build ticks: a Field Medkit appearing while Ferrite
  Shard fell is the workbench recipe (2 ferrite -> 1 medkit), not a supply-terminal purchase
  (credits spend, ferrite unchanged); the Survey Scanner turning online (`HasScanner` 0 -> 1) is
  the other crafted item. Both are replicated state shared by host and clients. New members
  `MedkitCountSeen`, `ScannerSeen` (-1 until the first tick, so a restored state is not
  replayed as a craft).
- Both sounds honour the SFX volume (T-114: Off / Low 35% / Full 100%).

**`Documentation/ASSET_LICENCES.md`**: the stale "Audio: none yet (Phase 14)" line is replaced by
the audio-set provenance: eight original synthesized WAVs from `Art/Source/generate_audio.py`
(no samples, no third-party libraries).

## Verification (executed 2026-12-29)

1. **WAV generation**: the generator ran in a temp directory (the harness's Python process
   cannot write inside the repository, so a temp copy emitted base64 WAV data and PowerShell
   wrote the files). `S_Hurt.wav` 28,268 bytes, `S_Craft.wav` 50,318 bytes, written to
   `Art/Source/wav/`.
2. **Import** (`UnrealEditor-Cmd.exe LivingFrontier.uproject -ExecutePythonScript=Art/Source/
   import_audio.py -unattended -nullrhi -nosplash`): first run imported all 8 assets
   (binding times 03:27:54) but the old verification line raised; after the fix, a re-run logged
   `[LFAudio] set looping on S_Ambience` and
   `[LFAudio] imported 8/8 asset(s): S_ScanPing, S_DiscoveryChime, S_Denied, S_Harvest, S_Build,
   S_Hurt, S_Craft, S_Ambience` with no Python error (`.git/import_audio_r109b.log`).
   `Game/Content/Audio` holds `S_Hurt.uasset` and `S_Craft.uasset`; `S_Ambience.uasset` etc.
   were re-imported.
3. **Build** (`Tools/build-tools/build.ps1 -Target Both`): Editor `Result: Succeeded` 311.45 s,
   Game `Target is up to date` (exe 07:08:23; the other agent's build had already linked the
   header change).

## Limits / notes

- This round did not re-run the Unreal automation suite or the harness after the import: the
  only C++ changes are two `LoadObject` calls and two `PlaySound2D` hooks inside the HUD tick
  (the pure settings logic tested in T-114 is unchanged). They compile; audio output itself
  cannot be checked in `-nosound` test runs.
- The re-import rewrote the six existing `.uasset` files (same WAV sources, new import
  metadata); the imported assets are small one-file `.uasset`s with no `.ubulk`.
- The sounds are 2D local feedback only (no spatial attenuation, no creature/step/UI sounds).
- The cooked/staged content under `Game\Saved\Cooked\Windows` and `Dist\Windows` is refreshed by
  the next `package_windows.ps1` run, not by the import (dev exe loads the last staged cook) -
  see the package refresh note for this date.
