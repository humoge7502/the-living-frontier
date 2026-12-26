#include "LFVisualCapture.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "LFGameplay.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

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
		{FVector(-600.f, -600.f, 170.f), FRotator(-8.f, 45.f, 0.f), TEXT("01_spawn_ground")},
		// 2. Elevated three-quarter: does the basin read as a place, not a scatter of props?
		{FVector(-4500.f, -4500.f, 2200.f), FRotator(-22.f, 45.f, 0.f), TEXT("02_basin_wide")},
		// 3. Close on a ferrite cluster: crystal silhouette and emissive read.
		{FVector(300.f, 300.f, 380.f), FRotator(-25.f, 135.f, 0.f), TEXT("03_ferrite_close")},
		// 4. Tree/rock line: repetition check on the authored scenery.
		{FVector(6000.f, -3000.f, 900.f), FRotator(-12.f, 150.f, 0.f), TEXT("04_scenery_line")},
		// 5. Looking back at spawn from range: overall composition and horizon.
		{FVector(0.f, -9000.f, 3000.f), FRotator(-18.f, 90.f, 0.f), TEXT("05_from_range")},
	};
}

void ALFVisualCapture::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogLFGameplay, Log,
		TEXT("LFVisualCapture: %d vantage points queued (dwell %.1fs). Real renderer required."),
		Shots.Num(), DwellSeconds);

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

	if (!bShotRequested && DwellTimer >= DwellSeconds)
	{
		bShotRequested = true;

		// Name each file by vantage point so a reviewer can tell which check failed.
		const FString ShotName = FString::Printf(TEXT("%s_%s"), *ShotPrefix, Shots[ShotIndex].Name);
		FScreenshotRequest::RequestScreenshot(ShotName, /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
		++ShotsCaptured;

		UE_LOG(LogLFGameplay, Log, TEXT("LFVisualCapture: captured '%s' from %s"),
			*ShotName, *Shots[ShotIndex].Location.ToCompactString());
	}

	// Give the renderer a couple of frames to write the PNG before moving on.
	if (bShotRequested && DwellTimer >= DwellSeconds + 1.0f)
	{
		Advance();
	}
}

void ALFVisualCapture::Advance()
{
	++ShotIndex;
	DwellTimer = 0.f;
	bShotRequested = false;

	if (!Shots.IsValidIndex(ShotIndex))
	{
		const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/Windows"));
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
