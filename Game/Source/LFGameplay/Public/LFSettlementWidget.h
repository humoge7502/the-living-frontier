#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFSettlementWidget.generated.h"

class UBorder;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Settlement / structures overview (all-C++ UMG, same construction pattern as the inventory panel).
 *
 * Opened with the Settlement action (N). Lists the player-built structures the client receives from
 * the replicated world: owner name, structure id and distance from the local pawn, grouped into an
 * owner summary (the local player's own structures are marked "you"). Settlement boundaries,
 * permissions and persistence live server-side in ALFSettlementRegistry; this panel is a reader
 * of what is replicated to every client.
 */
UCLASS()
class LFGAMEPLAY_API ULFSettlementWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	/** Rebuilds the owner summary and structure list from the replicated ALFStructure actors. */
	void Refresh(ALivingFrontierCharacter* Character);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> SummaryText;
	UPROPERTY() TObjectPtr<UTextBlock> ListText;

	bool bPanelOpen = false;
};
