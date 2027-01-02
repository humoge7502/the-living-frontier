#include "LFMissionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "LFMissionComponent.h"
#include "LivingFrontierCharacter.h"

void ULFMissionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MissionRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MissionPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MissionBox"));
	Panel->SetContent(Box);
	LFApplyFramedGlassPanel(WidgetTree, Root, Panel);

	auto AddText = [this, Box](const FString& Text, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Box->AddChildToVerticalBox(Block);
		return Block;
	};

	AddText(TEXT("FRONTIER CONTRACTS"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("L closes this panel. Contracts complete themselves from your surveyed sites and built structures; rewards are granted once by the server."), 10, FLinearColor(0.65f, 0.74f, 0.82f));
	SummaryText = AddText(FString(), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	ListText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFMissionWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFMissionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFMissionWidget::Refresh(ALivingFrontierCharacter* Character)
{
	if (!SummaryText || !ListText)
	{
		return;
	}
	if (!Character)
	{
		SummaryText->SetText(FText::FromString(TEXT("No local character yet.")));
		ListText->SetText(FText::FromString(TEXT("-")));
		return;
	}

	const TArray<FLFMissionDef>& Defs = ULFMissionComponent::GetMissionDefs();
	int32 Completed = 0;
	TArray<FString> Lines;
	Lines.Reserve(Defs.Num());
	for (const FLFMissionDef& Def : Defs)
	{
		const bool bDone = Character->HasCompletedMission(Def.Id);
		if (bDone)
		{
			++Completed;
		}
		const bool bUnlocked = Def.PrerequisiteId.IsEmpty() || Character->HasCompletedMission(Def.PrerequisiteId);
		const TCHAR* Mark = bDone ? TEXT("[DONE]") : (bUnlocked ? TEXT("[ACTIVE]") : TEXT("[LOCKED]"));

		FString Progress;
		if (Def.Id == TEXT("mission_first_light"))
		{
			Progress = FString::Printf(TEXT("surveyed %d/1 site"), Character->GetDiscoveryCount());
		}
		else if (Def.Id == TEXT("mission_foothold"))
		{
			Progress = FString::Printf(TEXT("structures built %d/1"), Character->GetStructuresBuilt());
		}
		else if (Def.Id == TEXT("mission_cartographer"))
		{
			Progress = FString::Printf(TEXT("surveyed %d/3 sites"), Character->GetDiscoveryCount());
		}
		else if (Def.Id == TEXT("mission_frontier_steward"))
		{
			Progress = FString::Printf(TEXT("structures built %d/3, level %d/2"), Character->GetStructuresBuilt(), Character->GetProgressionLevel());
		}
		else if (Def.Id == TEXT("mission_long_survey"))
		{
			Progress = FString::Printf(TEXT("surveyed %d/5 sites, level %d/5"), Character->GetDiscoveryCount(), Character->GetProgressionLevel());
		}

		// Contracts without a numeric progress field (Beacon of Hope, The Whole Basin) used to
		// print a stray leading "|" where the progress counter would be.
		FString Line = FString::Printf(TEXT("%s  %s\n     %s"), Mark, *Def.Title, *Def.Objective);
		if (Progress.IsEmpty())
		{
			Line += FString::Printf(TEXT("\n     reward: +%d credits, +%d XP"), Def.RewardCredits, Def.RewardXp);
		}
		else
		{
			Line += FString::Printf(TEXT("\n     %s   |   reward: +%d credits, +%d XP"), *Progress, Def.RewardCredits, Def.RewardXp);
		}
		if (!bDone && !bUnlocked)
		{
			Line += TEXT("\n     locked - finish the previous contract first");
		}
		Lines.Add(Line);
	}

	SummaryText->SetText(FText::FromString(FString::Printf(TEXT("Completed %d of %d contracts"), Completed, Defs.Num())));
	ListText->SetText(FText::FromString(FString::Join(Lines, TEXT("\n\n"))));
}
