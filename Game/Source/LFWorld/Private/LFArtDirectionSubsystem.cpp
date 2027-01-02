#include "LFArtDirectionSubsystem.h"

#include "LFArtCapture.h"
#include "LFWorld.h"

#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"

void ULFArtDirectionSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Presentation only. Editor/asset worlds and commandlets never build the rig,
	// and -nullrhi headless test runs must stay completely untouched so the
	// authority / multiplayer gates see no extra rendering actors.
	if (!World->IsGameWorld())
	{
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("nullrhi")))
	{
		return;
	}

	EnsureRig();

	// The LFART visual-regression capture is an explicit, separate switch so a
	// normal play session never spawns the cinematic camera director.
	if (bRigReady && !bArtCaptureSpawned &&
		FParse::Param(FCommandLine::Get(), TEXT("lfartqa")))
	{
		bArtCaptureSpawned = true;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ALFArtCapture* Capture = World->SpawnActor<ALFArtCapture>(
			ALFArtCapture::StaticClass(),
			FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector::OneVector),
			Params))
		{
			UE_LOG(LogLFWorld, Display,
				TEXT("LFArtDirection: LFART capture director spawned (-lfartqa)."));
		}
	}
}

void ULFArtDirectionSubsystem::EnsureRig()
{
	if (bRigReady)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Spawn our own unbound grade volume rather than adopting/mutating a volume
	// another agent or the map may own. Unbound + high-ish priority means its
	// overridden settings apply everywhere while leaving every other property
	// under the engine/map defaults.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	GradeVolume = World->SpawnActor<APostProcessVolume>(
		APostProcessVolume::StaticClass(),
		FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector::OneVector),
		Params);

	if (GradeVolume)
	{
		GradeVolume->bUnbound = true;
		GradeVolume->Priority = 100.f;
		ApplyGameplayGrade();

		UE_LOG(LogLFWorld, Display,
			TEXT("LFArtDirection: gameplay post grade volume created (priority 100)."));
	}

	// Mark ready even if the volume spawn was refused so a bad environment cannot
	// make this subsystem retry/spawn every frame.
	bRigReady = true;
}

void ULFArtDirectionSubsystem::ApplyGameplayGrade()
{
	if (!GradeVolume)
	{
		return;
	}

	FPostProcessSettings& Settings = GradeVolume->Settings;

	// Restrained, gameplay-first grade: gentle warmth, a small exposure lift,
	// contact AO, controlled bloom and a light vignette. Film grain stays at zero
	// during play (grain is reserved for the cinematic capture grade).
	Settings.bOverride_WhiteTemp = 1;
	Settings.WhiteTemp = 6300.f;

	Settings.bOverride_AutoExposureBias = 1;
	Settings.AutoExposureBias = 0.20f;

	Settings.bOverride_AmbientOcclusionIntensity = 1;
	Settings.AmbientOcclusionIntensity = 0.72f;
	Settings.bOverride_AmbientOcclusionRadius = 1;
	Settings.AmbientOcclusionRadius = 220.f;

	Settings.bOverride_BloomIntensity = 1;
	Settings.BloomIntensity = 0.58f;
	Settings.bOverride_BloomThreshold = 1;
	Settings.BloomThreshold = 1.15f;

	Settings.bOverride_VignetteIntensity = 1;
	Settings.VignetteIntensity = 0.24f;

	Settings.bOverride_FilmSlope = 1;
	Settings.FilmSlope = 0.90f;
	Settings.bOverride_FilmToe = 1;
	Settings.FilmToe = 0.45f;
	Settings.bOverride_FilmShoulder = 1;
	Settings.FilmShoulder = 0.30f;

	Settings.bOverride_ColorSaturation = 1;
	Settings.ColorSaturation = FVector4(1.07f, 1.07f, 1.07f, 1.0f);

	Settings.bOverride_ColorContrast = 1;
	Settings.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.0f);

	// Split-tone instead of a flat white balance: cool violet-grey shadows and warm
	// amber-gold highlights (reference targets), leaving midtone regolith natural.
	Settings.bOverride_ColorGainShadows = 1;
	Settings.ColorGainShadows = FVector4(0.99f, 1.00f, 1.02f, 1.0f);

	Settings.bOverride_ColorGainHighlights = 1;
	Settings.ColorGainHighlights = FVector4(1.03f, 1.00f, 0.96f, 1.0f);

	Settings.bOverride_FilmGrainIntensity = 1;
	Settings.FilmGrainIntensity = 0.0f;
}
