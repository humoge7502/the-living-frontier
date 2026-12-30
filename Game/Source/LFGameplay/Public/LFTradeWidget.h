#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFTradeWidget.generated.h"

class UTextBlock;
class UEditableTextBox;
class UBorder;

/**
 * In-game trading panel (all-C++ UMG, same pattern as the HUD).
 *
 * Opened with the Trade action (T). The panel shows the single active offer brokered by
 * ALFTradeSession and lets the player enter credit amounts and Offer / Accept / Cancel. It
 * performs no trade logic itself: buttons call Server RPCs on the local character's persistence
 * component and the server (and the backend) decide everything.
 */
UCLASS()
class LFGAMEPLAY_API ULFTradeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	void SetPanelOpen(bool bOpen);
	bool IsPanelOpen() const { return bPanelOpen; }

private:
	UFUNCTION() void OnOfferClicked();
	UFUNCTION() void OnAcceptClicked();
	UFUNCTION() void OnCancelClicked();
	UFUNCTION() void OnCloseClicked();

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UTextBlock> HeaderText;
	UPROPERTY() TObjectPtr<UEditableTextBox> GiveBox;
	UPROPERTY() TObjectPtr<UEditableTextBox> RequestBox;
	bool bPanelOpen = false;
};
