#include "LFVisualCapture.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMemory.h"
#include "Kismet/GameplayStatics.h"
#include "LFGameplay.h"
#include "LFPlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHIStats.h"
#include "UnrealClient.h"

namespace
{
	// Perf sampling collected while the 19-shot capture runs (real rendered frames, 1280x720).
	TArray<float> GPerfFrameMs;
	int32 GPerfDrawCallsMax = 0;
	int32 GPerfPrimsMax = 0;

	void LogCapturePerf()
	{
		if (GPerfFrameMs.Num() == 0)
		{
			return;
		}
		TArray<float> Sorted = GPerfFrameMs;
		Sorted.Sort();
		float Sum = 0.f;
		for (float V : Sorted)
		{
			Sum += V;
		}
		const float Avg = Sum / Sorted.Num();
		const float P50 = Sorted[Sorted.Num() / 2];
		const float P95 = Sorted[FMath::Clamp(FMath::FloorToInt(Sorted.Num() * 0.95f), 0, Sorted.Num() - 1)];
		const float Max = Sorted.Last();

		FTextureMemoryStats TexStats;
		RHIGetTextureMemoryStats(TexStats);
		const double TexMB = double(TexStats.StreamingMemorySize + TexStats.NonStreamingMemorySize) / (1024.0 * 1024.0);
		const FPlatformMemoryStats Mem = FPlatformMemory::GetStats();
		int32 ScalLevel = -1;
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			ScalLevel = Settings->GetOverallScalabilityLevel();
		}

		UE_LOG(LogLFGameplay, Log,
			TEXT("LF_PERF rendered capture: frames=%d avg=%.2fms p50=%.2f p95=%.2f max=%.2f avgFps=%.1f | scal=%d | drawCallsMax=%d primsMax=%d | texMem=%.1fMB | procMemUsed=%.0fMB peak=%.0fMB"),
			Sorted.Num(), Avg, P50, P95, Max, Avg > 0.f ? 1000.f / Avg : 0.f, ScalLevel,
			GPerfDrawCallsMax, GPerfPrimsMax, TexMB,
			double(Mem.UsedPhysical) / (1024.0 * 1024.0), double(Mem.PeakUsedPhysical) / (1024.0 * 1024.0));
	}
}

ALFVisualCapture::ALFVisualCapture()
{
	PrimaryActorTick.bCanEverTick = true;
	// Local presentation-only helper: it must never exist on a client's wire.
	bReplicates = false;
	SetActorHiddenInGame(true);
	SetCanBeDamaged(false);

	// Vantage points over the LandingBasin blockout (ground is a 400m slab at Z=0,
	// workbench near the origin, ferrite nodes from 900cm out, trees to 185m).
	// Each shot is chosen to answer a specific question rather than to look pretty:
	Shots = {
		// 1. Ground-level player view: is the explorer the right size next to the workbench?
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("01_spawn_ground"), false},
		// 2. Elevated three-quarter: does the basin read as a place, not a scatter of props?
		{FVector(-4500.f, -4500.f, 2200.f), FRotator(-22.f, 45.f, 0.f), TEXT("02_basin_wide"), false},
		// 3. Close on a ferrite cluster: crystal silhouette and emissive read.
		{FVector(300.f, 300.f, 380.f), FRotator(-25.f, 135.f, 0.f), TEXT("03_ferrite_close"), false},
		// 4. Tree/rock line: repetition check on the authored scenery.
		{FVector(6000.f, -3000.f, 900.f), FRotator(-12.f, 150.f, 0.f), TEXT("04_scenery_line"), false},
		// 5. Looking back at spawn from range: overall composition and horizon.
		{FVector(0.f, -9000.f, 3000.f), FRotator(-18.f, 90.f, 0.f), TEXT("05_from_range"), false},
		// 6. Same vantage as 1 with the UMG HUD composited in (KI-044: no capture ever showed
		//    the HUD, prompts, objectives or toasts — every earlier shot used bShowUI=false).
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("06_spawn_hud"), true, 0},
		// 7. Inventory panel open over the same view: proves a UMG panel (not just the HUD)
		//    builds a real widget tree and renders (KI-046 regression guard).
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("07_inventory_panel"), true, static_cast<uint8>(ELFCapturePanel::Inventory)},
		// 8-17. Every remaining all-C++ panel opened for one shot (same guard as shot 7): the
		//    panels were built blind while all 12 widgets rendered nothing, so each needs a frame.
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("08_map"), true, static_cast<uint8>(ELFCapturePanel::Map)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("09_crafting"), true, static_cast<uint8>(ELFCapturePanel::Crafting)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("10_social"), true, static_cast<uint8>(ELFCapturePanel::Social)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("11_character_sheet"), true, static_cast<uint8>(ELFCapturePanel::CharacterSheet)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("12_settlement"), true, static_cast<uint8>(ELFCapturePanel::Settlement)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("13_mission"), true, static_cast<uint8>(ELFCapturePanel::Mission)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("14_settings"), true, static_cast<uint8>(ELFCapturePanel::Settings)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("15_trade"), true, static_cast<uint8>(ELFCapturePanel::Trade)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("16_chat"), true, static_cast<uint8>(ELFCapturePanel::Chat)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("17_main_menu"), true, static_cast<uint8>(ELFCapturePanel::MainMenu)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("18_guild_panel"), true, static_cast<uint8>(ELFCapturePanel::Guild)},
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("19_market_panel"), true, static_cast<uint8>(ELFCapturePanel::Market)},
		// 20. HUD v2 controls overlay (F1): the full key reference panel (T-246) over the new
		//     vitals/nav/objectives panels - also proves the HUD redesign renders.
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("20_controls_overlay"), true, static_cast<uint8>(ELFCapturePanel::ControlsHelp)},
	};
}

void ALFVisualCapture::BeginPlay()
{
	Super::BeginPlay();

	GPerfFrameMs.Reset();
	GPerfDrawCallsMax = 0;
	GPerfPrimsMax = 0;

	// Optional scalability override for the preset sweep: -lfscal=0..3 (0 Low, 1 Medium, 2 High, 3 Epic).
	int32 ScalOverride = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("lfscal="), ScalOverride) && ScalOverride >= 0 && ScalOverride <= 3)
	{
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			Settings->SetOverallScalabilityLevel(ScalOverride);
			Settings->ApplyNonResolutionSettings();
			UE_LOG(LogLFGameplay, Log, TEXT("LFVisualCapture: scalability forced to %d"), ScalOverride);
		}
	}

	UE_LOG(LogLFGameplay, Log,
		TEXT("LFVisualCapture: %d vantage points queued (dwell %.1fs). Real renderer required."),
		Shots.Num(), DwellSeconds);

	// KI-044: launched from a 4:3 window (640x480 default) the 3D scene rendered as a 16:9
	// letterboxed strip with black bars top and bottom. Force a 16:9 1280x720 windowed frame
	// for unattended captures so every pixel belongs to the scene and shots are comparable.
	if (FApp::IsUnattended())
	{
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			Settings->SetScreenResolution(FIntPoint(1280, 720));
			Settings->SetFullscreenMode(EWindowMode::Windowed);
			Settings->ApplyResolutionSettings(false);
			UE_LOG(LogLFGameplay, Log, TEXT("LFVisualCapture: capture frame forced to 1280x720 windowed (16:9)."));
		}
	}

	// Put a real camera at the first vantage point and make it the view target, otherwise
	// the shots would be rendered from the player's default third-person view.
	if (Shots.Num() > 0 && GetWorld())
	{
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(
			ACameraActor::StaticClass(), Shots[0].Location, Shots[0].Rotation);
		if (Cam)
		{
			Cam->GetCameraComponent()->SetFieldOfView(80.f);
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				PC->SetViewTargetWithBlend(Cam, 0.f);
			}
		}
	}
}

void ALFVisualCapture::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Shots.IsValidIndex(ShotIndex))
	{
		return;
	}

	// Hold the first capture until auto-exposure/Lumen have ramped up, otherwise the opening
	// frame is captured black and looks like a rendering fault rather than a timing one.
	if (!bStartupDelayElapsed)
	{
		StartupElapsed += DeltaSeconds;
		if (StartupElapsed < StartupDelaySeconds)
		{
			return;
		}
		bStartupDelayElapsed = true;
		UE_LOG(LogLFGameplay, Log, TEXT("LFVisualCapture: startup delay elapsed (%.1fs), capturing."),
			StartupElapsed);
	}

	DwellTimer += DeltaSeconds;

	// Perf sampling: frame time + current draw calls/primitives while shots are captured.
	{
		GPerfFrameMs.Add(DeltaSeconds * 1000.f);
		GPerfDrawCallsMax = FMath::Max(GPerfDrawCallsMax, GNumDrawCallsRHI[0]);
		GPerfPrimsMax = FMath::Max(GPerfPrimsMax, GNumPrimitivesDrawnRHI[0]);
	}

	if (!bShotRequested && DwellTimer >= DwellSeconds)
	{
		bShotRequested = true;

		// Name each file by vantage point so a reviewer can tell which check failed.
		const FString ShotName = FString::Printf(TEXT("%s_%s"), *ShotPrefix, Shots[ShotIndex].Name);
		FScreenshotRequest::RequestScreenshot(ShotName, Shots[ShotIndex].bShowUI, /*bAddFilenameSuffix*/ false);
		++ShotsCaptured;

		UE_LOG(LogLFGameplay, Log, TEXT("LFVisualCapture: captured '%s' from %s (ui=%s)"),
			*ShotName, *Shots[ShotIndex].Location.ToCompactString(),
			Shots[ShotIndex].bShowUI ? TEXT("yes") : TEXT("no"));
	}

	// Give the renderer a couple of frames to write the PNG before moving on.
	if (bShotRequested && DwellTimer >= DwellSeconds + 1.0f)
	{
		Advance();
	}
}

void ALFVisualCapture::ApplyPanel(int32 Index)
{
	ALFPlayerController* LFPC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	if (!LFPC)
	{
		return;
	}
	// Close whatever the previous shot opened first so panels never stack across frames.
	LFPC->CloseInventory();
	LFPC->CloseMap();
	LFPC->CloseCrafting();
	LFPC->CloseSocial();
	LFPC->CloseCharacterSheet();
	LFPC->CloseSettlement();
	LFPC->CloseMission();
	LFPC->CloseSettings();
	LFPC->CloseTrade();
	LFPC->CloseChat();
	LFPC->CloseMainMenu();
	LFPC->CloseGuild();
	LFPC->CloseMarket();
	// The controls overlay (F1) is a HUD toggle rather than a panel widget: close it whenever a
	// shot starts so it never bleeds into the next frame.
	if (LFPC->IsHudHelpOpen())
	{
		LFPC->ToggleHudHelp();
	}

	if (!Shots.IsValidIndex(Index))
	{
		return;
	}

	switch (static_cast<ELFCapturePanel>(Shots[Index].Panel))
	{
	case ELFCapturePanel::Inventory: LFPC->OpenInventory(); break;
	case ELFCapturePanel::Map: LFPC->OpenMap(); break;
	case ELFCapturePanel::Crafting: LFPC->OpenCrafting(); break;
	case ELFCapturePanel::Social: LFPC->OpenSocial(); break;
	case ELFCapturePanel::CharacterSheet: LFPC->OpenCharacterSheet(); break;
	case ELFCapturePanel::Settlement: LFPC->OpenSettlement(); break;
	case ELFCapturePanel::Mission: LFPC->OpenMission(); break;
	case ELFCapturePanel::Settings: LFPC->OpenSettings(); break;
	case ELFCapturePanel::Trade: LFPC->OpenTrade(); break;
	case ELFCapturePanel::Chat: LFPC->OpenChat(); break;
	case ELFCapturePanel::MainMenu: LFPC->OpenMainMenu(); break;
	case ELFCapturePanel::Guild: LFPC->OpenGuild(); break;
	case ELFCapturePanel::Market: LFPC->OpenMarket(); break;
	case ELFCapturePanel::ControlsHelp: LFPC->ToggleHudHelp(); break;
	default: break;
	}
}

void ALFVisualCapture::Advance()
{
	++ShotIndex;
	DwellTimer = 0.f;
	bShotRequested = false;
	ApplyPanel(Shots.IsValidIndex(ShotIndex) ? ShotIndex : -1);

	if (!Shots.IsValidIndex(ShotIndex))
	{
		const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/Windows"));
		LogCapturePerf();
		UE_LOG(LogLFGameplay, Log, TEXT("LFVisualCapture: done - %d shot(s) requested into %s"),
			ShotsCaptured, *Dir);
		// Quit so an unattended visual-QA run terminates on its own. Guarded so the same code
		// path is safe in a normal play session, where this actor is never spawned.
		if (FApp::IsUnattended() && GetWorld())
		{
			GetWorld()->GetFirstPlayerController()->ConsoleCommand(TEXT("quit"));
		}
		return;
	}

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (ACameraActor* Cam = Cast<ACameraActor>(PC->GetViewTarget()))
		{
			Cam->SetActorLocationAndRotation(Shots[ShotIndex].Location, Shots[ShotIndex].Rotation);
		}
	}
}
