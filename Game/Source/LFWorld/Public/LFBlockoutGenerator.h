#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFBlockoutGenerator.generated.h"

class UHierarchicalInstancedStaticMeshComponent;

UCLASS()
class LFWORLD_API ALFBlockoutGenerator : public AActor
{
	GENERATED_BODY()

public:
	ALFBlockoutGenerator();

protected:
	virtual void BeginPlay() override;

private:
	void BuildEcologicalScenery();
	UHierarchicalInstancedStaticMeshComponent* CreateSceneryHISM(const TCHAR* CompName, const TCHAR* MeshPath, bool bEnableCollision, float CullStartCm, float CullEndCm);
	void SpawnBlock(const FString& MeshPath, const FString& MaterialPath, const FTransform& Transform, bool bEnableCollision = true);
	FVector RandomGroundPoint(FRandomStream& Stream, float MinRadiusCm, float MaxRadiusCm) const;
};
