#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFWorkbench.generated.h"

class UStaticMeshComponent;
class ALivingFrontierCharacter;

/**
 * Phase 1 crafting station: spends 3x FerriteShard to grant the Survey Scanner
 * (longer interact range). Phase 2 moves this transaction server-side.
 */
UCLASS()
class LFGAMEPLAY_API ALFWorkbench : public AActor
{
	GENERATED_BODY()

public:
	ALFWorkbench();

	UFUNCTION(BlueprintCallable, Category = "LF|Crafting")
	bool TryCraftScanner(ALivingFrontierCharacter* Collector);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	FName RecipeResourceId = TEXT("FerriteShard");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LF|Crafting")
	int32 RecipeCost = 3;

private:
	UPROPERTY(VisibleAnywhere, Category = "LF|Crafting")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Crafting")
	TObjectPtr<UStaticMeshComponent> TopMesh;
};
