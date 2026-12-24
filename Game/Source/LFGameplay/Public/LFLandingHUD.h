#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "LFLandingHUD.generated.h"

class ULFGameHUDWidget;

/** Creates the Phase 1 HUD widget for the local player. */
UCLASS()
class LFGAMEPLAY_API ALFLandingHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<ULFGameHUDWidget> HUDWidget;
};
