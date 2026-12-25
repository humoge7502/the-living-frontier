#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFResourceNode.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/**
 * Harvestable ferrite node. Phase 2: charges are server-authoritative and replicated;
 * Harvest() only mutates on the server. Depletes per charge, then respawns.
 */
UCLASS()
class LFGAMEPLAY_API ALFResourceNode : public AActor
{
	GENERATED_BODY()

public:
	ALFResourceNode();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server-only. Returns false when out of charges or called without authority. */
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

	/** Applies charge-dependent presentation (scale / hidden / collision) on every machine. */
	void ApplyDepletionState();

	UFUNCTION()
	void OnRep_Charges();

private:
	void Respawn();

	UPROPERTY(VisibleAnywhere, Category = "LF|Resource")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(ReplicatedUsing = OnRep_Charges)
	int32 ChargesRemaining = 0;

	FTimerHandle RespawnTimer;
};
