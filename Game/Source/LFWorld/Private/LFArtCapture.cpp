#include "LFArtCapture.h"

#include "LFDayCycle.h"
#include "LFWorld.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericWindow.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

ALFArtCapture::ALFArtCapture()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false; // local presentation/QA helper only
	SetActorHiddenInGame(true);
	SetCanBeDamaged(false);

	BuildShots();
}

void ALFArtCapture::BuildShots()
{
	// Phase mapping (same as ALFDayCycle): Angle = t*2pi, SunHeight = sin(Angle).
	//   t=0.00 sunrise (sun on horizon), t=0.25 noon, t=0.50 sunset, t=0.75 midnight.
	// Low golden light is t~0.05-0.08 (morning) and t~0.44-0.49 (evening).
	// First five poses match ALFVisualCapture LFQA_01..05 for direct comparison;
	// their phases are chosen for low, directional, cinematic light.
	Shots = {
		// 1. Spawn / explorer scale, low warm morning.
		{ FVector(-600.f, -600.f, 170.f),  FRotator(-8.f, 45.f, 0.f),  TEXT("ART_01_spawn_morning"),      false, 0.07f },
		// 2. Elevated three-quarter basin read, golden afternoon.
		{ FVector(-4500.f, -4500.f, 2200.f), FRotator(-20.f, 45.f, 0.f), TEXT("ART_02_basin_wide_golden"), false, 0.455f },
		// 3. Crystal close-up. Location is a placeholder; BeginPlay retargets it to a real ResourceNode.
		{ FVector(300.f, 300.f, 380.f),    FRotator(-25.f, 135.f, 0.f), TEXT("ART_03_crystal_close"),     false, 0.46f },
		// 4. Tree / rock line, warm side light.
		{ FVector(6000.f, -3000.f, 900.f),  FRotator(-12.f, 150.f, 0.f), TEXT("ART_04_scenery_line"),      false, 0.43f },
		// 5. Basin from the far rim, late afternoon depth.
		{ FVector(0.f, -9000.f, 3000.f),    FRotator(-16.f, 90.f, 0.f),  TEXT("ART_05_from_range"),        false, 0.42f },
		// 6. Hero sunset over the basin (proven strong in cycle 1).
		{ FVector(-4500.f, -4500.f, 2200.f), FRotator(-18.f, 45.f, 0.f), TEXT("ART_06_basin_sunset"),     false, 0.485f },
		// 7. Sunset from the far rim.
		{ FVector(0.f, -9000.f, 3000.f),    FRotator(-14.f, 90.f, 0.f),  TEXT("ART_07_range_sunset"),     false, 0.485f },
		// 8. Night crystal close-up. Placeholder; BeginPlay retargets to a far ResourceNode.
		{ FVector(300.f, 300.f, 380.f),    FRotator(-22.f, 135.f, 0.f), TEXT("ART_08_crystal_night"),      false, 0.74f },
		// 9. Night basin from the far rim (keeps the central blockout structures small/out of the hero).
		{ FVector(0.f, -9000.f, 3000.f),    FRotator(-14.f, 90.f, 0.f),  TEXT("ART_09_basin_night"),       false, 0.74f },
		{ FVector(-600.f, -600.f, 170.f),  FRotator(-8.f, 45.f, 0.f),  TEXT("ART_10_spawn_dawn"),         false, 0.05f },
		{ FVector(3700.f, 5100.f, 195.f),  FRotator(-6.f, 72.f, 0.f),  TEXT("ART_11_pond_canopy"),        false, 0.08f },
		{ FVector(-14200.f, 11400.f, 1150.f), FRotator(6.f, 144.f, 0.f), TEXT("ART_12_hero_crystal_spire"), false, 0.47f },
		{ FVector(13600.f, -10400.f, 920.f), FRotator(-4.f, -42.f, 0.f), TEXT("ART_13_alien_ruin_dusk"),   false, 0.485f },
		// 14. New species grove: frames the SM_AlienTreeB / SM_FernTree / SM_FallenBranch cluster
		// placed at the pond approach / pond east in make_landing_basin.py.
		{ FVector(4450.f, 4850.f, 240.f), FRotator(-6.f, 64.f, 0.f), TEXT("ART_14_new_species_grove"), false, 0.10f },
	};
}

void ALFArtCapture::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogLFWorld, Display,
		TEXT("LFArtCapture: %d art vantage points queued (prefix %s, dwell %.1fs). Real renderer required."),
		Shots.Num(), *ShotPrefix, DwellSeconds);

	// Match the LFQA harness: force a 16:9 1280x720 window for unattended captures.
	if (FApp::IsUnattended())
	{
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			Settings->SetScreenResolution(FIntPoint(1280, 720));
			Settings->SetFullscreenMode(EWindowMode::Windowed);
			Settings->ApplyResolutionSettings(false);
		}
	}

	UWorld* World = GetWorld();

	// Adopt the map's lighting rig rather than spawning a competing sun/fog.
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		Sun = *It;
		SunLight = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		Fog = *It;
		FogComponent = Fog->FindComponentByClass<UExponentialHeightFogComponent>();
		break;
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		SkyLightActor = *It;
		SkyLightComponent = SkyLightActor->FindComponentByClass<USkyLightComponent>();
		break;
	}

	// Capture-only protection against the very large landmark point lights authored
	// for volumetric glow. ART_12/13 place the camera near those lights; their raw
	// intensities (11k-32k) blow the stone/crystal to white and hide geometry. The
	// shipped game and map assets are untouched because this runs only in -lfartqa.
	int32 ClampedPointLights = 0;
	for (TActorIterator<APointLight> It(World); It; ++It)
	{
		if (UPointLightComponent* PointLight = It->FindComponentByClass<UPointLightComponent>())
		{
			constexpr float CaptureMaxPointIntensity = 2600.f;
			if (PointLight->Intensity > CaptureMaxPointIntensity)
			{
				PointLight->SetIntensity(CaptureMaxPointIntensity);
				++ClampedPointLights;
			}
		}
	}
	UE_LOG(LogLFWorld, Display, TEXT("LFArtCapture: clamped %d landmark point light(s) for capture."), ClampedPointLights);

	// Deterministic time-of-day: the runtime ALFDayCycle advances continuously and
	// would fight the per-shot phase. This only runs inside the dedicated -lfartqa
	// capture process, so disabling its tick here never affects a real session.
	for (TActorIterator<ALFDayCycle> It(World); It; ++It)
	{
		It->SetActorTickEnabled(false);
	}

	// Retarget the close-up shots onto REAL resource nodes. Hardcoded coordinates
	// missed the crystals after generator/layout changes and could land inside
	// content. Resource nodes are native ALFResourceNode actors in LFGameplay; match
	// by class name so LFWorld needs no extra include/link dependency for a QA tool.
	auto ResolveCrystalShot = [this, World](const TCHAR* ShotTag, const FVector2D& Anchor, float MinRadius)
	{
		for (FArtShot& Shot : Shots)
		{
			if (!FCString::Stristr(Shot.Name, ShotTag))
			{
				continue;
			}

			AActor* BestNode = nullptr;
			float BestDistanceSq = TNumericLimits<float>::Max();

			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Candidate = *It;
				if (!Candidate || !Candidate->GetClass())
				{
					continue;
				}
				if (!Candidate->GetClass()->GetName().Contains(TEXT("ResourceNode")))
				{
					continue;
				}

				const FVector NodeLocation = Candidate->GetActorLocation();
				const float Radius = FVector2D(NodeLocation.X, NodeLocation.Y).Size();
				if (MinRadius > 0.f && Radius < MinRadius)
				{
					continue;
				}

				const float DistanceSq = FVector2D::DistSquared(
					FVector2D(NodeLocation.X, NodeLocation.Y), Anchor);
				if (DistanceSq < BestDistanceSq)
				{
					BestDistanceSq = DistanceSq;
					BestNode = Candidate;
				}
			}

			if (BestNode)
			{
				const FVector Target = BestNode->GetActorLocation();
				const FVector CameraLocation = Target + FVector(300.f, -300.f, 170.f);
				Shot.Location = CameraLocation;
				Shot.Rotation = (Target + FVector(0.f, 0.f, 50.f) - CameraLocation).Rotation();

				UE_LOG(LogLFWorld, Display,
					TEXT("LFArtCapture: retargeted %s to resource node at %s"),
					ShotTag, *Target.ToCompactString());
			}
			else
			{
				UE_LOG(LogLFWorld, Warning,
					TEXT("LFArtCapture: no resource node found for %s; keeping authored pose"), ShotTag);
			}
		}
	};

	// Day close-up: nearest node to the old crystal-camera anchor.
	ResolveCrystalShot(TEXT("ART_03"), FVector2D(300.f, 300.f), 0.f);
	// Night close-up: prefer a node well away from the central spawn structures.
	ResolveCrystalShot(TEXT("ART_08"), FVector2D(3500.f, 3500.f), 2500.f);

	// Cinematic grade volume, higher priority than the persistent gameplay grade.
	FActorSpawnParameters VolumeParams;
	VolumeParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CineVolume = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(),
		FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector::OneVector),
		VolumeParams);
	if (CineVolume)
	{
		CineVolume->bUnbound = true;
		CineVolume->Priority = 1000.f;
		ConfigureCinematicGrade();
	}

	if (Shots.Num() > 0)
	{
		const FArtShot& First = Shots[0];
		Cam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), First.Location, First.Rotation);
		if (Cam)
		{
			Cam->GetCameraComponent()->SetFieldOfView(80.f);
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				PC->SetViewTargetWithBlend(Cam, 0.f);
			}
		}
		ApplyTimeOfDay(First.CycleTime);
	}
}

void ALFArtCapture::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Shots.IsValidIndex(ShotIndex))
	{
		return;
	}

	// Wait for auto-exposure / Lumen / shadows to settle before the first frame.
	if (!bStartupDelayElapsed)
	{
		StartupElapsed += DeltaSeconds;
		if (StartupElapsed < StartupDelaySeconds)
		{
			return;
		}
		bStartupDelayElapsed = true;
		UE_LOG(LogLFWorld, Display, TEXT("LFArtCapture: startup delay elapsed, capturing."));
	}

	DwellTimer += DeltaSeconds;

	if (!bShotRequested && DwellTimer >= DwellSeconds)
	{
		bShotRequested = true;
		const FString ShotName = FString::Printf(TEXT("%s_%s"), *ShotPrefix, Shots[ShotIndex].Name);
		FScreenshotRequest::RequestScreenshot(ShotName, /*bShowUI=*/false, /*bAddFilenameSuffix=*/false);
		++ShotsCaptured;

		UE_LOG(LogLFWorld, Display, TEXT("LFArtCapture: captured '%s' (t=%.3f)"),
			*ShotName, Shots[ShotIndex].CycleTime);
	}

	// Give the renderer a little over a second to write the PNG before moving on.
	if (bShotRequested && DwellTimer >= DwellSeconds + 1.2f)
	{
		Advance();
	}
}

void ALFArtCapture::Advance()
{
	++ShotIndex;
	DwellTimer = 0.f;
	bShotRequested = false;

	if (!Shots.IsValidIndex(ShotIndex))
	{
		UE_LOG(LogLFWorld, Display,
			TEXT("LFArtCapture: done - %d shot(s) requested into %s"),
			ShotsCaptured, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/Windows")));

		// Dedicated capture switch: exit when the gallery is complete. Use the same
		// unattended console-quit path as ALFVisualCapture.
		if (UWorld* World = GetWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				PC->ConsoleCommand(TEXT("quit"));
			}
		}
		return;
	}

	const FArtShot& Next = Shots[ShotIndex];
	if (Cam)
	{
		Cam->SetActorLocationAndRotation(Next.Location, Next.Rotation);
	}
	ApplyTimeOfDay(Next.CycleTime);
}

void ALFArtCapture::ApplyTimeOfDay(float CycleTime)
{
	// Same phase model as ALFDayCycle so captured light matches the real cycle.
	const float Angle = CycleTime * 2.f * PI;
	const float SunHeight = FMath::Sin(Angle); // 1 = noon, <0 below horizon

	const float Day = FMath::Clamp((SunHeight + 0.04f) / 0.18f, 0.f, 1.f);
	const float NightBlend = FMath::Clamp(-SunHeight / 0.12f, 0.f, 1.f);
	const float DayPitch = -(FMath::Max(SunHeight, 0.f) * 78.f);
	const float Pitch = FMath::Lerp(DayPitch, -52.f, NightBlend);

	if (Sun)
	{
		FRotator Rot = Sun->GetActorRotation();
		Rot.Pitch = Pitch;
		Sun->SetActorRotation(Rot);
	}

	if (SunLight)
	{
		const float Horizon = 1.f - FMath::Clamp(SunHeight, 0.f, 1.f);
		const float Warmth = Horizon * Horizon * (1.f - NightBlend);
		const FLinearColor DayColor(1.f, 1.f - 0.35f * Warmth, 1.f - 0.60f * Warmth);
		const FLinearColor NightColor(0.55f, 0.68f, 1.0f);

		SunLight->SetLightColor(FMath::Lerp(DayColor, NightColor, NightBlend));
		// Strong warm key by day; a dim cool moon at night so emissive crystals lead.
		SunLight->SetIntensity(FMath::Max(11.0f * Day, 0.22f * NightBlend));
		SunLight->SetAtmosphereSunLight(NightBlend < 0.5f);
	}

	if (SkyLightComponent)
	{
		// Low night ambient keeps the world dark instead of uniformly blue-grey.
		SkyLightComponent->SetIntensity(FMath::Lerp(0.10f, 1.15f, Day));
	}

	if (FogComponent)
	{
		// Clearer than the runtime's 0.028-0.040 baseline so SkyAtmosphere aerial
		// perspective (not a uniform brown haze) supplies depth.
		const float TargetDensity = FMath::Lerp(0.011f, 0.020f, 1.f - Day);
		FogComponent->SetFogDensity(TargetDensity);
	}

	// Per-shot exposure: lift shadow detail in golden/sunset shots, pull night down
	// so auto-exposure does not flatten it into a bright blue scene.
	if (CineVolume)
	{
		const FString CurrentShotName = Shots.IsValidIndex(ShotIndex) ? FString(Shots[ShotIndex].Name) : FString();
		const bool bRuinShot = CurrentShotName.Contains(TEXT("ART_13"));
		const bool bHeroSpireShot = CurrentShotName.Contains(TEXT("ART_12"));
		const bool bPondShot = CurrentShotName.Contains(TEXT("ART_11"));

		float ExposureBias = 0.15f;
		if (NightBlend > 0.5f)
		{
			ExposureBias = -1.1f;
		}
		else if (CycleTime > 0.43f && CycleTime < 0.50f)
		{
			ExposureBias = 0.12f;
		}

		// These two cameras sit close to high-intensity cyan landmark lights and
		// emissive rune/crystal surfaces. Auto-exposure otherwise lets the bright
		// core clip to featureless white; pull exposure down for those setups only.
		if (bRuinShot)
		{
			ExposureBias = -2.35f;
		}
		else if (bHeroSpireShot)
		{
			ExposureBias = -1.25f;
		}
		else if (bPondShot)
		{
			ExposureBias = -0.85f;
		}

		const bool bHotEmissiveShot = bRuinShot || bHeroSpireShot || bPondShot;
		CineVolume->Settings.AutoExposureBias = ExposureBias;
		CineVolume->Settings.BloomIntensity = bHotEmissiveShot ? 0.30f : 0.85f;
		CineVolume->Settings.BloomThreshold = bHotEmissiveShot ? 2.2f : 1.15f;
	}
}

void ALFArtCapture::ConfigureCinematicGrade()
{
	if (!CineVolume)
	{
		return;
	}

	FPostProcessSettings& S = CineVolume->Settings;

	// Stronger than the gameplay grade but still restrained: warm white balance,
	// lifted contact AO, controlled bloom, a real vignette and a whisper of grain.
	S.bOverride_WhiteTemp = 1;
	S.WhiteTemp = 5900.f;

	S.bOverride_AutoExposureBias = 1;
	S.AutoExposureBias = 0.15f;

	S.bOverride_AmbientOcclusionIntensity = 1;
	S.AmbientOcclusionIntensity = 0.90f;

	S.bOverride_BloomIntensity = 1;
	S.BloomIntensity = 0.85f;

	S.bOverride_VignetteIntensity = 1;
	S.VignetteIntensity = 0.42f;

	S.bOverride_FilmGrainIntensity = 1;
	S.FilmGrainIntensity = 0.05f;
}
