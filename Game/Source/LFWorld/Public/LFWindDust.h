#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFWindDust.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Wind-blown dust motes: an instanced-static-mesh cloud of soft translucent specks drifting
 * with the wind inside a box that follows the camera. Atmosphere only - no collision, no gameplay.
 */
UCLASS()
class LFWORLD_API ALFWindDust : public AActor
{
	GENERATED_BODY()

public:
	ALFWindDust();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FMote
	{
		FVector Pos = FVector::ZeroVector;
		FRotator Rot = FRotator::ZeroRotator;
		float Scale = 1.f;
		float SpeedScale = 1.f;
		float Phase = 0.f;
	};

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ISM;

	TArray<FMote> Motes;
	float Elapsed = 0.f;
};
