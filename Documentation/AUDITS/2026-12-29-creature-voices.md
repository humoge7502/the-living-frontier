# 2026-12-29 - Creature vocalisations: grazer alarm call + predator growl (T-158)

## Why

Phase 14 lists creature sounds / movement audio and the creature bible had "No creature sounds,
vocalisations" as a gap. Wildlife was silent: the grazer herd flee and the predator chase were
visible but had no audio feedback. This adds two original synthesized voices and a replicated
voice event so every client hears them near the creature.

## What changed

- **`Art/Source/generate_audio.py`**: `grazer_call()` - two quick rising chirps (sweeps 520->700 Hz
  then 600->820 Hz, ~0.37 s); `predator_growl()` - a 72 Hz tone with a harmonic (144 Hz) and a
  9 Hz amplitude wobble plus low-passed noise, ~0.55 s; both written in `main()`.
- **`Art/Source/wav/S_GrazerCall.wav`** (32678 bytes) and **`S_PredatorGrowl.wav`** (48554 bytes):
  generated in memory in a temp copy of the generator and base64-emitted on stdout (a Python
  child cannot write the repo here), written to the repo by PowerShell; RIFF/WAVE headers verified.
- **`Art/Source/import_audio.py`**: `S_GrazerCall`, `S_PredatorGrowl` added to `ASSETS`.
  Headless import (`.git/import_audio_r121.log`): `imported 11/11 asset(s): ... S_GrazerCall,
  S_PredatorGrowl, S_Ambience`; the other nine `.uasset` files were re-written by the re-import.
- **`Game/Source/LFAI/Public/LFCreature.h` / `Private/LFCreature.cpp`**:
  - `virtual void GetLifetimeReplicatedProps(...)` override; `VoiceSerial` (`int32`,
    `ReplicatedUsing = OnRep_VoiceSerial`) and `VoiceKind` (`uint8`, `Replicated`) replicated with
    `DOREPLIFETIME`.
  - `BeginPlay` loads `S_GrazerCall` / `S_PredatorGrowl` by path into `GrazerVoiceSound` /
    `PredatorVoiceSound`.
  - `EnterState`: entering `Flee` as a grazer calls `Vocalize(1)`; entering `Chase` as a predator
    calls `Vocalize(2)`.
  - `Vocalize(Kind)` (server only): per-creature 2 s throttle (`LastVoiceTime`), sets `VoiceKind`,
    bumps `VoiceSerial`, plays locally on the host and logs
    `LF Ecology: <name> voice <kind> (serial N)`.
  - `OnRep_VoiceSerial` -> `PlayVoiceLocally(VoiceKind)`: scaled by `[LFAudio] SfxVolume` (Sound:
    Off is silent), manual distance falloff from the LOCAL player (full within 600 cm, fading to
    nothing at 2600 cm, skipped below 0.02), `PlaySound2D` at 0.8 x volume x falloff.
  Presentation only - the behaviour state itself stays server-side; no gameplay effect.
- **Docs**: `ASSET_LICENCES.md` audio entry -> eleven original synthesized WAVs with the two
  voices; `CREATURE_BIBLE.md` "Not implemented" line no longer claims there are no creature
  voices (two synthesized voice events exist; no idle/feed/sleep calls).

## Verification (executed 2026-12-29)

- **Import**: 11/11 assets imported, no Python error (`.git/import_audio_r121.log`).
- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 359.57 s, Game Succeeded 24.09 s,
  exe 19:27:14, exit 0.
- **Automation**: **Found 10 automation tests, 10 Success / 0 Fail** (`.git/automation_r121.log`).
- **2-client harness** (`.git/harness_r121.md`, 100 s): **26/26 gates PASS**, server authority
  **19 passed / 0 failed**, no Fatal error / Ensure condition lines. Server log voice events
  (3):
  - `LF Ecology: LFPredator_2147482151 voice 2 (serial 1)` at 14:08:50.898
  - `LF Ecology: LFGrazer_2147482154 voice 1 (serial 1)` at 14:08:57.882
  - `LF Ecology: LFGrazer_2147482152 voice 1 (serial 1)` at 14:08:57.936
- No automation test covers the voice logic (state-machine/harness-only evidence, like the
  creature AI itself).

## Limits / notes

- **Not audibly verified**: the harness runs with `-nosound`; there was no listening test, so
  audibility/mix balance is unverified. Evidence is the imported assets, the load path, the
  server-side trigger log lines and the code path.
- Only two voices (grazer flee call, predator chase growl). No Idle/Feed/Sleep/Regroup calls, no
  predation-kill sound, no pitch/random variation, no species beyond the existing two.
- Client-side `OnRep_VoiceSerial` playback is not proven in a running client here (the harness
  log lines are the server-side trigger); the replicated serial/kind and the OnRep are exercised
  only as far as the server log shows. The sound is 2D (`PlaySound2D`) with a manual distance
  falloff from the local player, not a true 3D attenuation model.
- The throttle is 2 s per creature; a whole herd fleeing can still play several calls at once
  (the harness log shows two grazers calling 54 ms apart).
- `LFAI` now includes `LFClientSettings.h` for the SFX volume (LFAI already depends on LFGameplay).
