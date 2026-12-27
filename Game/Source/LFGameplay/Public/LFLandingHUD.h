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

	/**
	 * The live HUD widget, or null before BeginPlay has run.
	 *
	 * Exposed so input handlers on the character can drive HUD-only panels (the survey archive)
	 * without the widget having to poll for a key it cannot see.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|HUD")
	ULFGameHUDWidget* GetHUDWidget() const { return HUDWidget; }

private:
	UPROPERTY()
	TObjectPtr<ULFGameHUDWidget> HUDWidget;
};
