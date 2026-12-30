#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFSocialWidget.generated.h"

class UBorder;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Social / players panel (all-C++ UMG, same construction pattern as the inventory panel).
 *
 * Opened with the Social action (O). Lists every player controller in this world from the
 * replicated player list: display name, level, and distance from the local pawn (the local player
 * is marked "you"). It is a reader only - the list comes from replicated actors, not from a
 * server query. Friends / party / guild features are not implemented yet; this is the presence
 * surface the co-op slice can rely on.
 */
UCLASS()
class LFGAMEPLAY_API ULFSocialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	/** Rebuilds the player list from the replicated controllers/pawns. */
	void Refresh(ALivingFrontierCharacter* LocalPawn);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> PlayersText;

	bool bPanelOpen = false;
};
