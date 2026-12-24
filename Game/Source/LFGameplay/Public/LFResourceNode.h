#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFResourceNode.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/**
 * Harvestable resource node (Phase 1 slice: local authority; Phase 2 moves
 * validation server-side — the verb stays Harvest(collector)).
 * Depletes per charge, then respawns after RespawnDelaySeconds.
 */
UCLASS()
class LFGAMEPLAY_API ALFResourceNode : public AActor
{
	GENERATED_BODY()

public:
	ALFResourceNode();

	UFUNCTION(BlueprintCallable, Category = "LF|Resource")
	bool Harvest(ALivingFrontierCharacter* Collector);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Resource")
	FName ResourceId = TEXT("FerriteShard");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Resource")
	int32 YieldPerHarvest = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Resource")
	int32 MaxCharges = 3;

protected:
	virtual void BeginPlay() override;

private:
	void Respawn();

	UPROPERTY(VisibleAnywhere, Category = "LF|Resource")
	TObjectPtr<UStaticMeshComponent> Mesh;

	int32 ChargesRemaining = 0;
	FTimerHandle RespawnTimer;
};
