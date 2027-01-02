#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFDayCycle.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class ASkyLight;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class USkyLightComponent;

/**
 * Phase 1 atmosphere-lite: a slow sun cycle (pitch sweep + warm low-sun tint)
 * and gentle fog-density drift so the basin breathes over time.
 * Full weather system (storms, precipitation) is a later graphics task.
 */
UCLASS()
class LFWORLD_API ALFDayCycle : public AActor
{
	GENERATED_BODY()

public:
	ALFDayCycle();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(EditAnywhere, Category = "LF|DayCycle")
	float DayLengthSeconds = 300.f;

	UPROPERTY()
	TObjectPtr<ADirectionalLight> Sun;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> SunLight;

	UPROPERTY()
	TObjectPtr<AExponentialHeightFog> Fog;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> FogComponent;

	UPROPERTY()
	TObjectPtr<ASkyLight> SkyLightActor;

	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLightComponent;

	/** Star dome actor (tag LF_Stars), shown only once the sky darkens. */
	UPROPERTY()
	TObjectPtr<AActor> StarsActor;

	/** Rain streak actor (tag LF_Rain), shown only during a rain shower. */
	UPROPERTY()
	TObjectPtr<AActor> RainActor;

	float TimeOfDay = 0.35f; // 0..1 fraction through the cycle

	/** Edge detector for the periodic dust-front log line. */
	bool bFrontWasActive = false;

	/** Edge detector for the rain-shower log line. */
	bool bRainWasActive = false;
};
