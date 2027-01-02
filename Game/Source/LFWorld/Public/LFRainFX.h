#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFRainFX.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Rain shower effect: an instanced-static-mesh cloud of thin streak cards falling fast inside
 * a camera-following box. Shown/hidden by ALFDayCycle (actor tag LF_Rain); atmosphere only.
 */
UCLASS()
class LFWORLD_API ALFRainFX : public AActor
{
	GENERATED_BODY()

public:
	ALFRainFX();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FDrop
	{
		FVector Pos = FVector::ZeroVector;
		FRotator Rot = FRotator::ZeroRotator;
		float Scale = 1.f;
		float FallSpeed = 1400.f;
	};

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ISM;

	TArray<FDrop> Drops;
};
