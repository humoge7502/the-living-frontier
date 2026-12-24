#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFDayCycle.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;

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

	float TimeOfDay = 0.35f; // 0..1 fraction through the cycle
};
