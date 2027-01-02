#include "LFSettlementWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "LFStructure.h"
#include "LivingFrontierCharacter.h"

void ULFSettlementWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SettlementRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SettlementPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SettlementBox"));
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

	AddText(TEXT("SETTLEMENTS & STRUCTURES"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("N closes this panel. Structures come from the replicated world; settlement boundaries and permissions live server-side."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	SummaryText = AddText(FString(), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	AddText(TEXT("STRUCTURES IN VIEW"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	ListText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFSettlementWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFSettlementWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFSettlementWidget::Refresh(ALivingFrontierCharacter* Character)
{
	if (!SummaryText || !ListText)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !Character)
	{
		SummaryText->SetText(FText::FromString(TEXT("No local character yet.")));
		ListText->SetText(FText::FromString(TEXT("-")));
		return;
	}

	const FString LocalName = Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : FString();

	TMap<FString, int32> OwnerCounts;
	TArray<FString> Lines;
	int32 Total = 0;
	int32 Mine = 0;
	const FVector PawnLoc = Character->GetActorLocation();
	for (TActorIterator<ALFStructure> It(World); It; ++It)
	{
		++Total;
		const FString Owner = It->GetOwnerCharacterName().IsEmpty() ? FString(TEXT("(unowned)")) : It->GetOwnerCharacterName();
		const bool bMine = !LocalName.IsEmpty() && Owner == LocalName;
		if (bMine)
		{
			++Mine;
		}
		OwnerCounts.FindOrAdd(Owner)++;
		const float Metres = FVector::Dist(It->GetActorLocation(), PawnLoc) / 100.f;
		Lines.Add(FString::Printf(TEXT("%s  -  %s  -  %.0f m%s"), *It->GetStructureId(), *Owner, Metres, bMine ? TEXT("  (yours)") : TEXT("")));
	}

	FString Summary = FString::Printf(TEXT("Structures in view: %d    yours: %d"), Total, Mine);
	for (const TPair<FString, int32>& Pair : OwnerCounts)
	{
		Summary += FString::Printf(TEXT("\n  %s  -  %d structure(s)%s"), *Pair.Key, Pair.Value,
			(!LocalName.IsEmpty() && Pair.Key == LocalName) ? TEXT("  (you)") : TEXT(""));
	}
	SummaryText->SetText(FText::FromString(Summary));

	if (Lines.Num() == 0)
	{
		ListText->SetText(FText::FromString(TEXT("No structures in view. Press B to build one.")));
	}
	else
	{
		Lines.Sort();
		ListText->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
	}
}
