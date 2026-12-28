# PLATFORM SUPPORT — THE LIVING FRONTIER

## Matrix (honest status)

| Target | Status | Evidence / blocker |
|---|---|---|
| Windows PC x64 (Development) | **Built and tested** | UE 5.7.4 at `C:\Users\shubh\Epic Games\UE_5.7`; `Build.bat LivingFrontier Win64 Development` exits 0; 2-client harness 26/26 gates PASS (2026-12-28). |
| Windows PC x64 (Editor build) | **Supported** | `LivingFrontierEditor Win64 Development` target exists and builds. |
| Windows PC packaged candidate | **Packaged and smoke-verified** | `Tools/build-tools/package_windows.ps1` → `Dist/Windows`; packaged candidate refreshes are recorded in `Documentation/AUDITS/` (`2026-12-28-packaged-refresh-worldevents.md` and earlier). Not a production installer and no clean-machine install test has been recorded. |
| Windows dedicated server (`LivingFrontierServer`) | **Blocked — external** | `LivingFrontierServer.Target.cs` exists, but the Launcher engine installation has no `Win64` `Server` platform in `InstalledPlatforms` (KI-007). Listen-server mode (`LivingFrontier.exe "LandingBasin?Listen" -port=7777`) is the working multiplayer fallback. |
| macOS / Linux client | **Not built** | No engine install for those platforms; not attempted. |
| Android | **Not built** | No Android SDK/NDK installed; no mobile input design; not attempted. |
| iOS | **Not built** | No macOS/Xcode host; not attempted. |
| Consoles | **Not built** | No partner approval, SDKs, dev hardware or certification; not attempted. |

## What the architecture already abstracts

- **Input**: gameplay input is bound through `UInputComponent` actions (`Interact`, `Scan`, `Sprint`, `Build`, `Demolish`, panel toggles, `Trade`), not hard-coded key polling. Keyboard keys are bound in `ALFPlayerController`; a gamepad/remap layer would bind the same action names.
- **UI**: all panels are C++ `UUserWidget` classes (`ULF*Widget`) constructed in `NativeConstruct`; no widget Blueprints to port. UI scale is a single persisted setting (`ULFGameHUDWidget` read path `[LFAccessibility] HudScale`).
- **Gameplay authority**: state lives on the server (`ALivingFrontierCharacter`, `ULFPersistenceComponent`, `ALFSettlementRegistry`, `ALFWorldEventDirector`, `ALFChatRelay`); clients receive replicated state. The same C++ gameplay runs in listen-server and single-player `-lfautotest` modes.
- **Backend**: Nakama over HTTP (authentication, RPCs) and WebSocket (realtime), confined to `LFNetworking` (`ULFNakamaClient`). The game server talks to Nakama as an ordinary authenticated account — no engine- or OS-specific code.
- **Save compatibility**: optional fields default cleanly — `discoveries`, `missions`, `economyRevision`, `worldEvent` on character/world documents are optional; old documents load as empty/zero and are rewritten on the next save.
- **Protocol**: versioned RPC set in `Backend/nakama/index.js` (`lf_save_character`, `lf_load_character`, `lf_list_characters`, `lf_create_character`, `lf_transfer_credits`, `lf_trade_offer/accept/cancel`, `lf_save_world`, `lf_load_world`, chat archive RPCs). No protocol-version negotiation exists yet, so a client/server version mismatch is a compatibility risk.

## Explicit non-claims

No mobile, console, cross-play or cross-platform identity work has been built or tested. No claim of "runs on X" is made for any platform without a build and test log in `Documentation/AUDITS/`.
