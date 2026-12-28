#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFWorkbench.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/**
 * Crafting station: spends 3x FerriteShard to grant the Survey Scanner (longer interact
 * range). Phase 2: the transaction runs on the server only; the bench replicates so
 * clients see it, but holds no client-authoritative state.
 */
UCLASS()
class LFGAMEPLAY_API ALFWorkbench : public AActor
{
	GENERATED_BODY()

public:
	ALFWorkbench();

	/** Server-only. Returns false without authority, when already owned, or when short. */
	UFUNCTION(BlueprintCallable, Category = "LF|Crafting")
	bool TryCraftScanner(ALivingFrontierCharacter* Collector);

	/**
	 * Server-only. Crafts a Field Medkit from MedkitCost x FerriteShard (at most MaxMedkits held).
	 * The item is a normal inventory stack ("Medkit") and is used with the Use Medkit action (H).
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Crafting")
	bool TryCraftMedkit(ALivingFrontierCharacter* Collector);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	FName RecipeResourceId = TEXT("FerriteShard");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 RecipeCost = 3;

	/** Ferrite Shard cost of one Field Medkit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 MedkitCost = 2;

	/** How many Field Medkits one character may carry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 MaxMedkits = 5;

	/** XP granted for crafting a Field Medkit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 XpPerMedkit = 60;

	/** XP granted for a successful craft. Larger than a harvest: crafting is the rarer verb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 XpPerCraft = 120;

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Crafting")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Crafting")
	TObjectPtr<UStaticMeshComponent> TopMesh;
};
