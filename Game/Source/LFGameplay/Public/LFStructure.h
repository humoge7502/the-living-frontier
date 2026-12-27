#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFStructure.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/**
 * A player-built structure: the "build" verb of the gather -> craft -> build loop.
 *
 * Phase 2 rules, matching the rest of the codebase:
 *  - The server alone decides whether a placement is legal and who owns the result. A client
 *    cannot spawn one, cannot choose its own arbitrary location, and cannot rename the owner.
 *  - Construction cost is spent through ALivingFrontierCharacter::RemoveResource, which is
 *    already server-only, so an under-resourced or client-driven attempt is refused by the
 *    same path that guards harvesting and crafting.
 *  - The actor replicates so every client sees what was built.
 *
 * Deliberately not a general building framework yet: one structure class with data-driven cost
 * and size proves the loop end to end, which is the prerequisite for persisting it.
 */
UCLASS()
class LFGAMEPLAY_API ALFStructure : public AActor
{
	GENERATED_BODY()

public:
	ALFStructure();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** One resource requirement for a structure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Build")
	FName CostResourceId = TEXT("FerriteShard");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Build")
	int32 CostAmount = 8;

	/** XP granted once when the structure is completed. Building rewards converting, not hoarding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Build")
	int32 XpPerBuild = 200;

	/**
	 * Server-only. Charges the builder, stamps ownership and reports success.
	 * Returns false with no mutation (and no spawned actor) when the builder cannot pay.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool TryCompleteConstruction(ALivingFrontierCharacter* Builder);

	/** Name of the character that paid for this structure. Replicated: clients display it. */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FString GetOwnerCharacterName() const { return OwnerCharacterName; }

	/** True once the server has charged a builder. A structure exists only after this. */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool IsConstructionComplete() const { return bConstructionComplete; }

	/** What this structure costs, as a display string ("8 x FerriteShard"). */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FString GetCostDescription() const;

protected:
	UFUNCTION()
	void OnRep_ConstructionComplete();

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Build")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(ReplicatedUsing = OnRep_ConstructionComplete)
	bool bConstructionComplete = false;

	UPROPERTY(Replicated)
	FString OwnerCharacterName;
};
