# 2026-12-29 - Music bed: original 32 s four-chord pad loop S_Music (T-171)

## Why

Phase 14 lists music / dynamic music transitions; the audio register had "No music tracks yet".
The game had a 12 s ambience drone, footsteps, creature voices, a UI tick and action sounds, but
no music. This adds one original synthesized looping music bed, played quietly under the ambience.

## What changed

- **`Art/Source/generate_audio.py`**: `music_loop(dur=32.0)` - a slow four-chord pad loop
  (A minor 110/130.81/164.81 Hz, F major 87.31/110/130.81 Hz, C major 130.81/164.81/196 Hz, G major
  98/123.47/146.83 Hz), one 8 s chord each. Every voice is a sine fundamental plus a softer octave;
  each chord fades in over 1.6 s and out over 2.2 s so the level is zero at every chord boundary and
  the wrap point is silent (seamless 32 s loop). Written in `main()` as `S_Music.wav`.
- **`Art/Source/wav/S_Music.wav`** (2822444 bytes = 32.0 s, 44.1 kHz mono 16-bit, RIFF/WAVE
  verified): rendered in memory in a temp copy of the generator and base64-emitted on stdout (a
  Python child cannot write the repo here), written by PowerShell.
- **`Art/Source/import_audio.py`**: `S_Music` added to `ASSETS` and to `LOOPING`
  (`{"S_Ambience", "S_Music"}`). Headless import (`.git/import_audio_r125b.log`, third attempt -
  the first two editor runs did not finish loading on the overloaded machine):
  `imported 13/13 asset(s): ... S_UI, S_Music, S_Ambience` and `set looping on S_Music`;
  `S_Music.uasset` = 611510 bytes.
- **`LFGameplay/Public/LFGameHUDWidget.h` / `Private/LFGameHUDWidget.cpp`**: `MusicSound`
  (`USoundBase`) and `MusicComponent` (`UAudioComponent`) mirroring the ambience pair; loaded in
  `NativeConstruct` from `/Game/Audio/S_Music.S_Music` and spawned with
  `SpawnSound2D(this, MusicSound, 0.22f * FLFClientSettings::GetSfxVolume())` (loops because the
  asset is authored/imported looping). `ApplySfxVolumeNow()` now also sets
  `MusicComponent->SetVolumeMultiplier(0.22f * SfxVolume)` so Sound: Off / Low / Full affect the
  music live together with the ambience (0.35), one-shots and footsteps.
- **Docs**: `ASSET_LICENCES.md` audio entry -> thirteen original synthesized WAVs with `S_Music`
  (a looping music bed) and the "no music" wording updated.

## Verification (executed 2026-12-29/30)

- **Import**: 13/13 assets imported; `set looping on S_Music` (`.git/import_audio_r125b.log`);
  `Game/Content/Audio/S_Music.uasset` exists.
- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 1150.46 s; Game "Target is up to date"
  (exe 01:47:49), exit 0. (The tree at build time included the other agent's T-169 KI-040 harness
  fix, committed `0afc6c3` during the build. Note: the HUD cpp half of this change was swept
  into the other agent's T-170 commit `f48c8ca` (it was in the working tree when they committed
  the HUD file); this task commits the header, audio sources, asset and docs.)
- **Automation**: **Found 10 automation tests, 10 Success / 0 Fail** (`.git/automation_r125.log`).
- **2-client harness** (`.git/harness_r125.md`, 100 s): **26/26 gates PASS**, server authority
  **19 passed / 0 failed**.

## Limits / notes

- **Not audibly verified**: all runs use `-nosound`; no listening test. The music's musical
  quality, level balance against the ambience (0.22 vs 0.35) and loop seamlessness are unverified
  by ear - evidence is the generated waveform, the imported looping asset, the load path and the
  regression runs.
- One 32 s static loop; no layers, no dynamic transitions, no combat/exploration music states, no
  separate music volume setting (it follows SfxVolume).
- The pure-Python synthesis of 32 s (1.41 M samples) is slow in the generator (one-off tooling).
- No automation test asserts the music component plays.
