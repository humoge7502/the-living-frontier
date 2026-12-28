#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFSettingsWidget.generated.h"

class UBorder;
class UTextBlock;

/**
 * In-game settings and controls panel (all-C++ UMG, same construction pattern as the chat and
 * trade panels). Opened with Escape when no other panel is open.
 *
 * It shows the full controls list and lets the player pick a graphics quality preset, which is
 * applied through UGameUserSettings (the engine's own scalability levels) and saved. Everything
 * else in the game is server-authoritative; this is a local presentation option.
 */
UCLASS()
class LFGAMEPLAY_API ULFSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

	/** Test hook: runs the same preset the Low/Medium/High buttons call (T-039 probe). */
	void ApplyQualityForProbe(int32 Level);

private:
	UFUNCTION() void OnLowClicked();
	UFUNCTION() void OnMediumClicked();
	UFUNCTION() void OnHighClicked();
	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void OnQuitClicked();
	UFUNCTION() void OnHudNormalClicked();
	UFUNCTION() void OnHudLargeClicked();
	UFUNCTION() void OnLookSlowClicked();
	UFUNCTION() void OnLookNormalClicked();
	UFUNCTION() void OnLookFastClicked();

	/** Applies one of the engine's overall scalability levels and saves it. */
	void ApplyQuality(int32 Level);

	/** Shows the currently applied preset. */
	void RefreshQualityLabel();

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> QualityText;
	UPROPERTY() TObjectPtr<UTextBlock> HudScaleText;
	UPROPERTY() TObjectPtr<UTextBlock> LookSensitivityText;

	/** Shows the HUD size stored in [LFAccessibility] HudScale. */
	void RefreshHudScaleLabel();

	/** Shows the mouse-look sensitivity stored in [LFAccessibility] LookSensitivity. */
	void RefreshLookSensitivityLabel();

	/** Stores one preset and refreshes the label. */
	void ApplyLookSensitivity(float NewSensitivity);

	bool bPanelOpen = false;
};
