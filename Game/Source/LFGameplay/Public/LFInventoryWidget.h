#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFInventoryWidget.generated.h"

class UBorder;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Inventory & field-record panel (all-C++ UMG, same construction pattern as the settings panel).
 *
 * Opened with the Inventory action (I). It is a reader only: it lists the replicated inventory
 * stacks, credits, progression and Survey Scanner state of the local character. Nothing here is
 * authoritative - the server owns every value and replicates it.
 */
UCLASS()
class LFGAMEPLAY_API ULFInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	/** Rebuilds the text from the local character; the text block is only touched on a change. */
	void Refresh(ALivingFrontierCharacter* Character);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> InventoryText;

	bool bPanelOpen = false;
	/** Last text set on the block, so a steady inventory does not rebuild every tick. */
	FString LastText;
};
