#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LivingFrontierGameMode.generated.h"

/**
 * GameMode for the landing basin slice. Phase 2: spawns the optional test reporter
 * (`-lfautotest`) and relies on ALivingFrontierCharacter's replicated, server-authoritative
 * inventory/scanner for all player state.
 */
UCLASS()
class LFGAMEPLAY_API ALivingFrontierGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALivingFrontierGameMode();

	virtual void BeginPlay() override;
};
