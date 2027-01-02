#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFArtCapture.generated.h"

class ACameraActor;
class ADirectionalLight;
class AExponentialHeightFog;
class ASkyLight;
class APostProcessVolume;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class USkyLightComponent;

/**
 * Art-direction visual-regression capture (LFART_*.png).
 *
 * Companion to ALFVisualCapture (LFQA_*.png): the LFQA harness guards UI and
 * gameplay panels; this actor guards the ENVIRONMENT look. It reuses the proven
 * basin vantage points so an LFART frame can be compared directly against the
 * LFQA baseline from 2026-12-31, adds golden-hour / sunset / night passes, and
 * applies a stronger *cinematic* grade for promotional-style captures while the
 * live game keeps the restrained ULFArtDirectionSubsystem grade.
 *
 * It is spawned only by ULFArtDirectionSubsystem when the process is launched
 * with -lfartqa, so a normal play session never creates it. During the capture
 * process it temporarily owns the sun / fog / sky and disables the map's
 * ALFDayCycle tick for deterministic time-of-day; this is a dedicated screenshot
 * process, never a gameplay session.
 */
UCLASS()
class LFWORLD_API ALFArtCapture : public AActor
{
	GENERATED_BODY()

public:
	ALFArtCapture();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Filename prefix so art frames never overwrite the LFQA evidence set. */
	UPROPERTY(EditAnywhere, Category = "LF|ArtQA")
	FString ShotPrefix = TEXT("LFART");

	/** Seconds to settle exposure / Lumen / shadows before each capture. */
	UPROPERTY(EditAnywhere, Category = "LF|ArtQA")
	float DwellSeconds = 3.5f;

	/** Extra ramp before the first shot (auto-exposure + Lumen warm-up). */
	UPROPERTY(EditAnywhere, Category = "LF|ArtQA")
	float StartupDelaySeconds = 9.0f;

private:
	/** One camera pose + the day-cycle phase to light it with. */
	struct FArtShot
	{
		FVector Location;
		FRotator Rotation;
		const TCHAR* Name;
		bool bShowUI;
		/** 0..1 phase using the same mapping as ALFDayCycle (0.25 = noon). */
		float CycleTime;
	};

	void BuildShots();
	void Advance();

	/** Deterministic sun / sky / fog for a given ALFDayCycle-style phase. */
	void ApplyTimeOfDay(float CycleTime);

	/** Stronger cinematic grade used only by this capture process. */
	void ConfigureCinematicGrade();

	TArray<FArtShot> Shots;
	int32 ShotIndex = 0;
	float DwellTimer = 0.0f;
	bool bShotRequested = false;
	int32 ShotsCaptured = 0;
	float StartupElapsed = 0.0f;
	bool bStartupDelayElapsed = false;

	UPROPERTY() TObjectPtr<ACameraActor> Cam = nullptr;
	UPROPERTY() TObjectPtr<ADirectionalLight> Sun = nullptr;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> SunLight = nullptr;
	UPROPERTY() TObjectPtr<AExponentialHeightFog> Fog = nullptr;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> FogComponent = nullptr;
	UPROPERTY() TObjectPtr<ASkyLight> SkyLightActor = nullptr;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLightComponent = nullptr;
	UPROPERTY() TObjectPtr<APostProcessVolume> CineVolume = nullptr;
};
