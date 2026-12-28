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

	/** True while the node is hidden and collision-disabled between depletion and respawn. */
	bool IsDepleted() const { return ChargesRemaining <= 0; }

	/**
	 * Credits paid per successful harvest.
	 *
	 * Credits were previously unreachable: nothing in the shipped game ever called AddCredits,
	 * so the currency existed only in tests. Paying a small bounty per unit gathered makes the
	 * balance a real consequence of play, which also means it is worth persisting.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Resource")
	int32 CreditBountyPerHarvest = 5;

	/** XP granted per successful harvest. Tuned so the first level-up lands in the opening run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Resource")
	int32 XpPerHarvest = 25;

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

	/**
	 * True when the authored ferrite-cluster mesh loaded instead of the Phase 1 cone.
	 * The blockout cone needed a 2.8x stretch to read as a deposit; the authored mesh is
	 * already authored at real size, so depletion must scale from 1.0 rather than from
	 * that blockout stretch. Kept out of UPROPERTY: it is fixed at construction.
	 */
	bool bUsingAuthoredMesh = false;

	FTimerHandle RespawnTimer;
};
