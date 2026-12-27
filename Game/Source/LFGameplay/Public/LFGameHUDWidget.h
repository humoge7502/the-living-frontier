#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFGameHUDWidget.generated.h"

class UTextBlock;

/** Phase 1 HUD (all-C++ UMG): ferrite count, scanner state, interact prompt, controls reminder. */
UCLASS()
class LFGAMEPLAY_API ULFGameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UTextBlock> FerriteText;

	/** Server-replicated health ("Health: 88 / 100"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> HealthText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ScannerText;

	UPROPERTY()
	TObjectPtr<UTextBlock> CreditsText;

	/** Level and XP toward the next level ("Level 2 (35 / 400 XP)"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> LevelText;

	/** Persistence status ("loaded seq 3" / "offline: ...") or hidden when persistence is off. */
	UPROPERTY()
	TObjectPtr<UTextBlock> PersistText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PromptText;

	/** Survey journal progress ("Sites charted: 2 / 4"). */
	UPROPERTY()
	TObjectPtr<UTextBlock> JournalText;

	/** Replicated server counters; only visible when the run uses -lfautotest. */
	UPROPERTY()
	TObjectPtr<UTextBlock> NetTestText;
};
