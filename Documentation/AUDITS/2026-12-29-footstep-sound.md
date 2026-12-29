# 2026-12-29 - Footstep sound: S_Footstep synthesized, imported, played while walking (T-151)

## Why

Phase 14 lists footsteps / movement audio, and the audio register had no footstep sound ("No
music tracks, creature/footstep/UI sounds yet"). Movement was silent apart from the ambience
drone. This adds the ninth original synthesized sound and plays it on a walk/sprint cadence for
the local player only.

## What changed

- **`Art/Source/generate_audio.py`**: new `footstep()` - a quiet low thud (96 Hz decaying sine)
  mixed with a short low-passed noise scuff (`noise_burst`), ~0.16 s, and a
  `write_wav("S_Footstep.wav", footstep())` entry in `main()`. Same pure-stdlib synthesis style
  as the other eight sounds; no samples.
- **`Art/Source/wav/S_Footstep.wav`**: generated (14156 bytes, 44.1 kHz mono 16-bit PCM, RIFF/WAVE
  header verified). Because a Python child process cannot write inside the repo here, the
  generator was imported in a temp copy, `footstep()` was rendered to an in-memory WAV and
  base64-emitted on stdout, and PowerShell wrote the bytes into the repo (the documented
  workaround from the earlier audio rounds).
- **`Art/Source/import_audio.py`**: `S_Footstep` added to `ASSETS`.
- **Import**: `UnrealEditor-Cmd -ExecutePythonScript=Art/Source/import_audio.py -unattended
  -nullrhi` (`.git/import_audio_r117.log`): `imported 9/9 asset(s): S_ScanPing, S_DiscoveryChime,
  S_Denied, S_Harvest, S_Build, S_Hurt, S_Craft, S_Footstep, S_Ambience`. The new
  `Game/Content/Audio/S_Footstep.uasset` exists; the other eight `.uasset` files were re-written
  by the re-import (same WAV sources).
- **`LivingFrontierCharacter.h/.cpp`**: `FootstepSound` (`UPROPERTY`, loaded in `BeginPlay` from
  `/Game/Audio/S_Footstep.S_Footstep` like `ScanPingSound`/`DeniedSound`) and `FootstepTimer`.
  `Tick()` gains a block before the server-only early return: only when `IsLocallyControlled()`
  and alive, on the ground (`GetCharacterMovement()->IsMovingOnGround()`) and moving faster than
  40 cm/s, the timer counts down; on expiry it plays `PlaySound2D(this, FootstepSound,
  SfxVolume * 0.7f)` when volume > 0 and resets the timer to
  `clamp(180 / Speed, 0.26, 0.7)` seconds - one step per ~180 cm of travel, so walking is slower
  and sprinting faster. Presentation only: never replicated, never gameplay state; scaled by
  `[LFAudio] SfxVolume` like the other sounds.
- **Docs**: `ASSET_LICENCES.md` audio entry -> nine original synthesized WAVs, S_Footstep listed,
  footstep removed from the "not yet" list.

## Verification (executed 2026-12-29)

- **Import**: 9/9 assets imported, no Python error; `S_Footstep` present in `/Game/Audio`.
- **Build**: `build.ps1 -Target Both` -> Editor Succeeded 41.18 s; Game target `Target is up to
  date` (exe 13:09:41, built with these sources in the tree), exit 0. A later comment-only edit
  (task id in a comment) did not change behaviour.
- **Automation**: `UnrealEditor-Cmd ... Automation RunTests LivingFrontier; Quit` ->
  **Found 10 automation tests, 10 Success / 0 Fail** (`.git/automation_r117.log`).
- **2-client harness**: two runs (`.git/harness_r117.md`, `.git/harness_r117b.md`) both
  **21 PASS / 5 FAIL**. The failures are the same chain from the harness's trade accept-wire
  probe (`TRADE ACCEPT WIRE PROBE FAILED - the offer went to 'Krishna-81EB8CE19089', not the
  armed client ...`), which then skips the cancel-wire, chat-wire, chat-refusals and sprint-wire
  gates. In both runs: `Server authority checks PASS 19 passed, 0 failed`, `In-game trade
  (offer/accept/reload) PASS - credits moved and were reloaded`, `discovery check D pass -
  second character charted the already-known site`, `discovery self-check complete - 4 passed,
  0 failed` (T-146/T-148 working), all panel probes PASS, world event announcement PASS.
  Server log shows the known KI-035 pattern: `trade wire probe PASS` then immediately `LF Trade:
  Only a party to this trade can cancel it.` - both clients fire the replicated
  `ServerRequestTrade`, the broker's pending offer belonged to the other client than the
  reporter's `TradeWireClientComponent`, so the reporter's cancel was refused and the accept
  probe armed 2 s later while `bTradePending` was still set (`A trade is already in progress`).
  This is in the harness reporter (not touched by this task) and is not related to the footstep
  change, which is client-local audio only. Not fixed here.

## Limits / notes

- **Not audibly verified**: the harness and headless runs use `-nosound`; there was no listening
  test and no measurement that the sound is audible in a real mix. Evidence is the asset being
  imported, the code loading it without warnings, and the logic path.
- One footstep sound for all surfaces (no grass/metal/stone variants), no jump/land/crouch
  sounds, no staffing/limping, no bobbing. The step timer is frame-rate independent but not
  unit-tested (no automation test for the cadence formula); its threshold (speed > 40 cm/s,
  ground only) and the 0.7 volume factor are not tuned against a recording.
- No UI click / interaction sounds, no creature sounds, no music (still open Phase 14 items).
- The Game exe used for the harness (13:09:41) was linked by the concurrent agent with these
  sources in the tree; the slow-join discovery self-check (T-150, `2e8b7de`) landed after it, so
  the harness results above are for the tree at the 13:09:41 exe, not for HEAD.
