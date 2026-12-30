#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFMissionWidget.generated.h"

class UBorder;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Frontier contracts / mission log panel (all-C++ UMG, opened with L).
 *
 * Reads the authored mission chain (ULFMissionComponent::GetMissionDefs) and the character's
 * replicated CompletedMissions list (ALivingFrontierCharacter::GetCompletedMissions): each
 * mission is shown as DONE, ACTIVE (prerequisite met, in progress) or LOCKED, with live progress
 * from server-replicated counters and the one-time credit/XP reward. The panel is a pure reader;
 * completion and rewards are decided only by the server-side ULFMissionComponent.
 */
UCLASS()
class LFGAMEPLAY_API ULFMissionWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

private:
	void Refresh(ALivingFrontierCharacter* Character);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> SummaryText;
	UPROPERTY() TObjectPtr<UTextBlock> ListText;

	bool bPanelOpen = false;
};
