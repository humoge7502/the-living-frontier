#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LivingFrontierGameMode.generated.h"

/** Phase 1 single-player GameMode. Multiplayer authority arrives in Phase 2 (dedicated server). */
UCLASS()
class LFGAMEPLAY_API ALivingFrontierGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALivingFrontierGameMode();
};
