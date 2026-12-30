#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFCraftingWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Workbench / crafting panel (all-C++ UMG, same construction pattern as the inventory panel).
 *
 * Opened with the Crafting action (C). It shows the one recipe the landing-basin workbench knows
 * (Survey Scanner, 3 x Ferrite Shard), whether the character can afford it and whether it is
 * already owned. The Craft button calls the same player-facing craft verb the game uses; the
 * server finds the workbench within reach and runs the production ALFWorkbench::TryCraftScanner
 * transaction (which re-checks cost and ownership), so the panel is never authoritative.
 */
UCLASS()
class LFGAMEPLAY_API ULFCraftingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	UFUNCTION() void OnCraftClicked();
	UFUNCTION() void OnMedkitClicked();
	UFUNCTION() void OnCloseClicked();

	/** Updates the affordability text and the Craft button from the local character. */
	void Refresh(ALivingFrontierCharacter* Character);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UButton> CraftButton;
	UPROPERTY() TObjectPtr<UTextBlock> CraftLabel;
	UPROPERTY() TObjectPtr<UTextBlock> MedkitStatusText;
	UPROPERTY() TObjectPtr<UButton> MedkitButton;
	UPROPERTY() TObjectPtr<UTextBlock> MedkitLabel;

	bool bPanelOpen = false;
};
