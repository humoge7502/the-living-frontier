#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFCharacterSheetWidget.generated.h"

class UBorder;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Character / equipment sheet (all-C++ UMG, same construction pattern as the inventory panel).
 *
 * Opened with the Character action (K). A reader of the replicated character state: pilot name,
 * health (now / level-scaled max), stamina, level and XP to the next level, credits, equipped
 * equipment (the Survey Scanner, with its effect) and lifetime counters (structures built,
 * sites charted). Nothing here is authoritative - the server owns every value.
 */
UCLASS()
class LFGAMEPLAY_API ULFCharacterSheetWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	/** Rebuilds the sheet from the local character and its player state. */
	void Refresh(ALivingFrontierCharacter* Character);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> StatsText;
	UPROPERTY() TObjectPtr<UTextBlock> EquipmentText;
	UPROPERTY() TObjectPtr<UTextBlock> ConsumablesText;
	UPROPERTY() TObjectPtr<UTextBlock> RespawnText;

	bool bPanelOpen = false;
};
