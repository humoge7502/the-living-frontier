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

	/**
	 * Picks the player start and clamps an implausible one.
	 *
	 * KI-024: players were observed spawning far above the basin (Z around 98,650 cm) and falling.
	 * The server's out-of-world recovery caught them, but the root cause is a PlayerStart placed
	 * above the playable world. Any start above the world ceiling is moved to the basin floor here
	 * so a fresh spawn never begins in free fall.
	 */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
};
