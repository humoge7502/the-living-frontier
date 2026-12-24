#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFBlockoutGenerator.generated.h"

/**
 * Phase 1 landing-basin blockout: deterministic (seeded) ground, rocks, trees
 * and resource nodes spawned at BeginPlay so the slice is playable without
 * hand-authored content. Replaced piece-by-piece by World Partition/PCG art
 * in the content phase (see Documentation/ART_BIBLE.md acceptance criteria).
 */
UCLASS()
class LFWORLD_API ALFBlockoutGenerator : public AActor
{
	GENERATED_BODY()

public:
	ALFBlockoutGenerator();

protected:
	virtual void BeginPlay() override;

private:
	void SpawnBlock(const FString& MeshPath, const FString& MaterialPath, const FTransform& Transform);
	FVector RandomGroundPoint(FRandomStream& Stream, float MinRadiusCm, float MaxRadiusCm) const;
};
