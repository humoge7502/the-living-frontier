# 2026-12-28 — Main-menu overlay: standalone boot shows it, hosted/autotest runs skip it

## What is in the tree (commit 024d210, authored jointly — content is the Host/Join widget)

`ULFMainMenuWidget` (`Game/Source/LFGameplay/Private/LFMainMenuWidget.cpp`, all-C++ UMG built in
`NativeConstruct`, same pattern as the settings/chat/trade panels):

- title "THE LIVING FRONTIER" + tagline + controls hint
- **Host world (listen server)** — `UGameplayStatics::OpenLevel(World, "LandingBasin", true, "listen")`
- **Join local server (127.0.0.1:7777)** — `APlayerController::ClientTravel("127.0.0.1:7777", TRAVEL_Absolute)`
- **Continue offline (single player)** — closes the overlay, game input back on
- **Quit to desktop** — `UKismetSystemLibrary::QuitGame`

`ALFPlayerController::BeginPlay` calls `OpenMainMenu()` only for a local controller when the process
is **not** `-lfautotest` / `-lfvisualqa` **and** the world is `NM_Standalone`. The standalone guard
was added after the first build: the PlayerController wiring called `OpenMainMenu()` unconditionally,
so after Host (`?listen` → `NM_ListenServer`) or Join (`NM_Client`) the menu would have been shown
again — and clicking Host again would have looped. `OpenMainMenu` creates the widget at Z-order 30,
`GameAndUI` input with cursor; `CloseMainMenu` hides it and returns to game-only input.

Log lines added for headless evidence:
`LF MainMenu: constructed (Host / Join / Offline / Quit)` and `LF MainMenu: open|closed`.

> Note: the commit message of 024d210 and the original T-041 row said "title, Play, Settings, Quit".
> That was the other agent's planned button set; the widget actually committed has the four
> Host/Join/Offline/Quit buttons above. T-041 was corrected to describe the real buttons.

## Verification (headless; no input injection possible)

1. **Standalone boot shows the menu** — `LivingFrontier.exe /Game/Maps/LandingBasin -nullrhi
   -unattended -nosplash -nosound -windowed` (no `-lfautotest`), log
   `Game/Saved/Cooked/Windows/LivingFrontier/Saved/Logs/smoke_mainmenu_standalone.log`:
   ```
   LF spawn: 'LFPlayerController_...' -> 'PlayerStart_0' at V(Z=250.00)
   LF MainMenu: constructed (Host / Join / Offline / Quit)
   LF MainMenu: open
   LF pawn spawn: 'LivingFrontierCharacter_...' at V(Z=250.00) (authority=1, local=1)
   ```
   No crash (crash folder dated 2026-12-26 is the only one; no new crash dump).
2. **Listen-server boot skips the menu** — `LivingFrontier.exe "LandingBasin?Listen" -port=7777
   -log -nullrhi -unattended -nosound -windowed`; the first 3 s after bind show
   `IpNetDriver listening on port 7777`, `LF spawn ... PlayerStart_0`, `LF pawn spawn ... Z=250`
   and **no `LF MainMenu` line** in the 69 KB log — the `NM_Standalone` guard works.
3. **Automated harness unaffected** — 2-client, 100 s, `-lfautotest`:
   **Verdict: all checks passed** (16/16 gates, see
   `2026-12-28-mainmenu-regression-2client.md`; the other agent's run of the same overlay is
   `2026-12-27-main-menu-regression-2client.md`, also 16/16). `-lfautotest` is excluded in
   BeginPlay so the menu never appears in harness runs.

## Limits / not claimed

- **No button was clicked.** The widget buttons use dynamic `OnClicked` delegates exactly like the
  settings panel; ownership/handler wiring compiles and the widget constructs and opens, but the
  Host/Join travels and Quit path were NOT exercised at runtime (no input injection in a headless
  environment). A click-driven test or a human pass is still needed to call them verified.
- The Address for Join is fixed to the documented local server (127.0.0.1:7777); there is no
  editable address field, no server browser, no account/login screen and no character creation /
  selection (those remain open slots for Phases 15/22).
- The overlay shows over a live standalone world (the pawn already exists behind it); "Continue
  offline" simply closes it. It is a front-end overlay, not a separate menu map.
