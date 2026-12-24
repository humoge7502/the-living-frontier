#include "LFDayCycle.h"

#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "EngineUtils.h"
#include "LFWorld.h"

ALFDayCycle::ALFDayCycle()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorEnableCollision(false);
}

void ALFDayCycle::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		Sun = *It;
		SunLight = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		Fog = *It;
		// GetComponent() on AExponentialHeightFog is editor-only data; resolve at runtime so
		// Game/Server targets compile and the day cycle still drives the fog density.
		FogComponent = Fog->FindComponentByClass<UExponentialHeightFogComponent>();
		break;
	}
	UE_LOG(LogLFWorld, Display, TEXT("LFDayCycle active (sun=%s fog=%s)"), Sun ? TEXT("yes") : TEXT("no"), Fog ? TEXT("yes") : TEXT("no"));
}

void ALFDayCycle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TimeOfDay = FMath::Fmod(TimeOfDay + DeltaSeconds / DayLengthSeconds, 1.f);
	const float Angle = TimeOfDay * 2.f * PI; // full cycle
	const float SunHeight = FMath::Sin(Angle); // -1..1
	const float Pitch = -12.f - 55.f * FMath::Abs(SunHeight);

	if (Sun)
	{
		FRotator Rot = Sun->GetActorRotation();
		Rot.Pitch = Pitch;
		Sun->SetActorRotation(Rot);

		if (UDirectionalLightComponent* Light = SunLight)
		{
			const float Warmth = 1.f - FMath::Abs(SunHeight); // warmer near horizon
			Light->SetLightColor(FLinearColor(1.f, 1.f - 0.25f * Warmth, 1.f - 0.45f * Warmth));
			Light->SetIntensity(FMath::Lerp(1.2f, 3.2f, FMath::Clamp(SunHeight * 1.6f + 0.25f, 0.f, 1.f)));
		}
	}

	if (Fog)
	{
		if (UExponentialHeightFogComponent* FogComp = FogComponent)
		{
			FogComp->SetFogDensity(0.012f + 0.006f * (0.5f + 0.5f * FMath::Sin(Angle * 2.f + 1.3f)));
		}
	}
}
