#include "LFDayCycle.h"

#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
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
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		SkyLightActor = *It;
		SkyLightComponent = SkyLightActor->FindComponentByClass<USkyLightComponent>();
		break;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(FName(TEXT("LF_Stars"))))
		{
			StarsActor = *It;
			break;
		}
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(FName(TEXT("LF_Rain"))))
		{
			RainActor = *It;
			break;
		}
	}
	UE_LOG(LogLFWorld, Display, TEXT("LFDayCycle active (sun=%s fog=%s sky=%s stars=%s rain=%s)"), Sun ? TEXT("yes") : TEXT("no"), Fog ? TEXT("yes") : TEXT("no"), SkyLightActor ? TEXT("yes") : TEXT("no"), StarsActor ? TEXT("yes") : TEXT("no"), RainActor ? TEXT("yes") : TEXT("no"));
}

void ALFDayCycle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TimeOfDay = FMath::Fmod(TimeOfDay + DeltaSeconds / DayLengthSeconds, 1.f);
	const float Angle = TimeOfDay * 2.f * PI; // full cycle
	const float SunHeight = FMath::Sin(Angle); // -1..1 (1 = noon, <0 = below horizon)

	// Full day-night cycle: the sun tracks from below the horizon through sunrise to noon
	// and back down to sunset. After sunset the directional light becomes a dim, cool
	// "moon" from a fixed high angle so night has identity but stays readable.
	const float Day = FMath::Clamp((SunHeight + 0.04f) / 0.18f, 0.f, 1.f);
	const float NightBlend = FMath::Clamp(-SunHeight / 0.12f, 0.f, 1.f);
	const float DayPitch = -(FMath::Max(SunHeight, 0.f) * 78.f);
	const float Pitch = FMath::Lerp(DayPitch, -52.f, NightBlend);
	// Weather: three dust fronts per day cycle. Each surge thickens the haze and dims the sun.
	const float Front = FMath::Pow(FMath::Max(0.f, FMath::Sin(Angle * 3.f + 0.9f)), 6.f);
	const bool bFrontActive = Front > 0.5f;
	// Rain: a shower phase offset from the dust fronts (three per day cycle). Rain dims the
	// sun/moon and adds haze; the LFRainFX actor (tag LF_Rain) is shown only while it rains.
	const float Rain = FMath::Pow(FMath::Max(0.f, FMath::Sin(Angle * 3.f + 3.4f)), 10.f);
	const bool bRaining = Rain > 0.25f;

	const float Horizon = 1.f - FMath::Clamp(SunHeight, 0.f, 1.f);
	const float Warmth = Horizon * Horizon * (1.f - NightBlend);

	if (Sun)
	{
		FRotator Rot = Sun->GetActorRotation();
		Rot.Pitch = Pitch;
		Rot.Yaw = 35.f + 18.f * FMath::Cos(Angle);
		Sun->SetActorRotation(Rot);

		if (UDirectionalLightComponent* Light = SunLight)
		{
			const FLinearColor DayCol(1.f, 1.f - 0.35f * Warmth, 1.f - 0.60f * Warmth);
			const FLinearColor NightCol(0.55f, 0.68f, 1.0f);
			Light->SetLightColor(FMath::Lerp(DayCol, NightCol, NightBlend));
			Light->SetIntensity(FMath::Max(11.0f * Day, 0.40f * NightBlend) * (1.f - 0.35f * Front) * (1.f - 0.45f * Rain));
			Light->SetAtmosphereSunLight(NightBlend < 0.5f);
		}
	}

	if (SkyLightActor)
	{
		if (USkyLightComponent* SkyLight = SkyLightComponent)
		{
			SkyLight->SetIntensity(FMath::Lerp(0.18f, 0.70f, Day));
		}
	}

	if (StarsActor)
	{
		StarsActor->SetActorHiddenInGame(Day > 0.05f);
	}

	if (RainActor)
	{
		RainActor->SetActorHiddenInGame(!bRaining);
	}
	if (bRaining != bRainWasActive)
	{
		UE_LOG(LogLFWorld, Display, TEXT("LFDayCycle: rain shower %s"), bRaining ? TEXT("starting") : TEXT("ending"));
		bRainWasActive = bRaining;
	}

	if (Fog)
	{
		if (UExponentialHeightFogComponent* FogComp = FogComponent)
		{
			FogComp->SetFogDensity(0.013f + 0.006f * (0.5f + 0.5f * FMath::Sin(Angle * 2.f + 1.3f)) + 0.020f * Front + 0.012f * Rain);

			const FLinearColor NoonFog(0.46f, 0.62f, 0.74f, 1.f);
			const FLinearColor GoldenFog(0.86f, 0.54f, 0.34f, 1.f);
			const FLinearColor NightFog(0.05f, 0.09f, 0.16f, 1.f);
			const FLinearColor DustFog(0.68f, 0.52f, 0.34f, 1.f);
			FLinearColor TargetFog = FMath::Lerp(NoonFog, GoldenFog, Warmth);
			TargetFog = FMath::Lerp(TargetFog, NightFog, NightBlend);
			TargetFog = FMath::Lerp(TargetFog, DustFog, FMath::Clamp(Front * 0.75f, 0.f, 0.75f));
			FogComp->SetFogInscatteringColor(TargetFog);

			const FLinearColor SunShaftCol = FMath::Lerp(
				FMath::Lerp(FLinearColor(0.95f, 0.88f, 0.76f, 1.f), FLinearColor(1.0f, 0.56f, 0.24f, 1.f), Warmth),
				FLinearColor(0.18f, 0.30f, 0.52f, 1.f),
				NightBlend);
			FogComp->SetDirectionalInscatteringColor(SunShaftCol);
			FogComp->SetVolumetricFogScatteringDistribution(FMath::Lerp(0.38f, 0.62f, Warmth));

			if (bFrontActive != bFrontWasActive)
			{
				UE_LOG(LogLFWorld, Display, TEXT("LFDayCycle: dust front %s (density surge %.3f)"),
					bFrontActive ? TEXT("rising") : TEXT("easing"), 0.022f * Front);
				bFrontWasActive = bFrontActive;
			}
		}
	}
}
