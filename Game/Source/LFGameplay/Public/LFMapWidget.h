#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFMapWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Survey map panel (all-C++ UMG, same construction pattern as the settings panel).
 *
 * Opened with the Map action (M). It draws a top-down plan of the Landing Basin: a numbered
 * marker for every discovery site this character has charted, and a YOU marker for the local
 * pawn. Under the map a legend lists the charted sites with their distance. Nothing here is
 * authoritative; the charted journal is replicated server state and the sites are replicated
 * world actors.
 */
UCLASS()
class LFGAMEPLAY_API ULFMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	/** Rebuilds markers and legend from the charted journal and the local pawn. */
	void Refresh(ALivingFrontierCharacter* Character);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UCanvasPanel> MapCanvas;
	UPROPERTY() TObjectPtr<UTextBlock> SummaryText;
	UPROPERTY() TObjectPtr<UTextBlock> LegendText;
	UPROPERTY() TObjectPtr<UTextBlock> PlayerLabel;
	UPROPERTY() TObjectPtr<UTextBlock> UnchartedLabel;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> SiteLabels;
	/** S = replicated structure, P = another player (replicated controllers). */
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ObjectLabels;

	bool bPanelOpen = false;
};
