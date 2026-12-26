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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	FName RecipeResourceId = TEXT("FerriteShard");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 RecipeCost = 3;

	/** XP granted for a successful craft. Larger than a harvest: crafting is the rarer verb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 XpPerCraft = 120;

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Crafting")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Crafting")
	TObjectPtr<UStaticMeshComponent> TopMesh;
};
