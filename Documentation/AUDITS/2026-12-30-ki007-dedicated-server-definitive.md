# KI-007 — dedicated-server target: definitive investigation (2026-12-30)

Status: **external blocker confirmed with a fresh reproduction and engine-source evidence.** The
previous note said the Launcher install was "awaiting Epic's optional server-support download".
This audit shows there is no such download for Server targets in this engine distribution, and why
the `-server` switch cannot turn the Game exe into a dedicated server either. The co-op path stays
a listen server inside the Game target (the approach all multiplayer evidence uses).

## 1. Fresh reproduction (2026-12-30, UE 5.7.4 at `C:\Users\shubh\Epic Games\UE_5.7`)

`LivingFrontierServer.Target.cs` exists (`Type = TargetType.Server`, all 8 modules). Building it:

```
Build.bat LivingFrontierServer Win64 Development -Project="C:\Users\shubh\game\Game\LivingFrontier.uproject" -WaitMutex -NoHotReload -NoUBA
```

Result (log `.git/ki007_server_build_attempt.log`, 27.26 s):

```
Creating makefile for LivingFrontierServer (no existing makefile)
Server targets are not currently supported from this engine distribution.

Result: Failed (OtherCompilationError)
```

Exit code 6. The failure is in UBT's target validation, before any compilation — not a code or
toolchain problem in this project.

## 2. Why: the installed build lists no Server platform at all

- `Engine/Config/BaseEngine.ini` `[InstalledPlatforms]` (`HasInstalledPlatformInfo=true`) lists
  **28 entries: PlatformType `Editor` and `Game` only** — Win64 Editor (Development/DebugGame),
  Win64 Game (DebugGame/Development/Shipping) and Game for Android/iOS/TVOS/Linux/LinuxArm64.
  There is **no `PlatformType="Server"` entry**.
- `Engine/Source/Programs/UnrealBuildTool/Configuration/UEBuildTarget.cs` (~line 1298) has three
  distinct refusal branches for installed builds:
  1. `<type> <platform> targets are not supported ... Download support for building <platform> <type> targets from the launcher.`
     (used when the target type/platform exists in the install list but was not downloaded);
  2. `Server targets are not currently supported from this engine distribution.`
     (when the target type is not in the install list at all);
  3. platform-specific variants.
  The build above prints branch **2**. So the launcher cannot "download" Server support here —
  the install does not know about Server targets even as a downloadable option. The earlier
  "awaiting Epic's optional server-support download" note was a hopeful assumption, not a path.

## 3. Why `-server` on the Game exe cannot substitute

`Engine/Source/Runtime/Core/Public/Misc/CoreMisc.h`:

```cpp
inline bool IsRunningDedicatedServer()
{
    if (FPlatformProperties::IsServerOnly()) return true;   // compile-time: IS_DEDICATED_SERVER
    if (FPlatformProperties::IsGameOnly())  return false;   // compile-time: UE_GAME  <-- Game target stops here
#if UE_EDITOR
    return (StaticDedicatedServerCheck() == 1);             // only an editor build honours -server
#else
    return false;
#endif
}
```

`WindowsPlatformProperties.h`: `IsGameOnly()` returns `UE_GAME`; `IsServerOnly()` returns
`IS_DEDICATED_SERVER`. The monolithic `LivingFrontier.exe` is a **Game** target, so
`IsRunningDedicatedServer()` is a compile-time `false` regardless of command-line switches — the
engine's dedicated-server code paths (including dedicated net-driver creation) never run in it.
This matches the 2026-12-25 observation that `-server` produced no net driver.

## 4. Accepted approach in this environment (unchanged, verified)

The **Win64 Game target is the server host**: `LivingFrontier.exe "LandingBasin?Listen" -port=7777
-nullrhi` creates a `GameNetDriver`/`IpNetDriver`, accepts real client processes and runs
server-authoritative gameplay (replicated inventory/health/structures, server re-traced interact,
authority self-checks 19/0, trade/chat/sprint RPC probes, 2/5/10/15-client harness runs). Under
`-nullrhi` it needs no window or human input, so it behaves operationally like a headless host
for testing. Differences from a true dedicated server that remain: the host process carries a
normal local player pawn (host participant), loads client-side subsystems (UI/audio/rendering
modules present, though `-nullrhi` skips rendering), and there is no `Server` build
configuration (Shipping-graded server binary, `-server` semantics, dedicated-only content
stripping).

## 5. What would actually unblock a Server target (not done here; needs owner action)

1. **Unreal Engine built from source** (Epic GitHub account linked to Epic account; 5.7 source;
   on this 24 GB laptop a full source build is hours and ~150-250 GB disk, and the machine is
   already below Epic's recommended spec — KI-004). High risk on this hardware.
2. **An engine distribution that ships Win64 Server target support** (a source-derived or
   vendor build). `Game/Source/LivingFrontierServer.Target.cs` stays in the repo and should build
   unchanged when such an engine is available.

Both need owner action / resources outside this environment (₹0 budget, no purchases). Until
then the release checklist keeps "dedicated-server target" as an explicit waived/external item,
not a verified one.

## Evidence files

- `.git/ki007_server_build_attempt.log` (fresh UBT output, 2026-12-30)
- `Engine/Config/BaseEngine.ini` `[InstalledPlatforms]` (read directly, 28 entries, no Server)
- `Engine/Source/Programs/UnrealBuildTool/Configuration/UEBuildTarget.cs` ~1298
- `Engine/Source/Runtime/Core/Public/Misc/CoreMisc.h` `IsRunningDedicatedServer()`
- `Engine/Source/Runtime/Core/Public/Windows/WindowsPlatformProperties.h` `IsServerOnly()/IsGameOnly()`
- `Documentation/AUDITS/2026-12-25-phase2-authority-evidence.md` (listen-server behaviour, original `-server` finding)
