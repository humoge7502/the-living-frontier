#include "LFCraftingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "LivingFrontierCharacter.h"

void ULFCraftingWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CraftingRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CraftingPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("CraftingBox"));
	Panel->SetContent(Box);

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

	auto AddButton = [this, Box](const FString& Label) -> UButton*
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* LabelBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelBlock->SetText(FText::FromString(Label));
		FSlateFontInfo Font = LabelBlock->GetFont();
		Font.Size = 13;
		LabelBlock->SetFont(Font);
		LabelBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.03f, 0.04f)));
		Button->AddChild(LabelBlock);
		Box->AddChildToVerticalBox(Button);
		return Button;
	};

	AddText(TEXT("WORKBENCH / CRAFTING"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("C closes this panel. You must be within reach of a workbench to craft."), 10, FLinearColor(0.6f, 0.7f, 0.75f));

	AddText(TEXT("RECIPES"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	AddText(TEXT("Survey Scanner  -  3 x Ferrite Shard"), 13, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("Extends the interact/scan reach from 3.5 m to 6.5 m. One-time craft."), 11, FLinearColor(0.78f, 0.83f, 0.88f));

	StatusText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));

	CraftButton = AddButton(TEXT("Craft Survey Scanner"));
	CraftButton->OnClicked.AddDynamic(this, &ULFCraftingWidget::OnCraftClicked);
	UButton* CloseButton = AddButton(TEXT("Close (C / Esc)"));
	CloseButton->OnClicked.AddDynamic(this, &ULFCraftingWidget::OnCloseClicked);

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFCraftingWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFCraftingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFCraftingWidget::Refresh(ALivingFrontierCharacter* Character)
{
	if (!StatusText)
	{
		return;
	}

	const int32 Ferrite = Character ? Character->GetResourceCount(FName(TEXT("FerriteShard"))) : 0;
	const bool bOwned = Character && Character->HasScanner();

	FString Status;
	if (!Character)
	{
		Status = TEXT("No local character yet.");
	}
	else if (bOwned)
	{
		Status = TEXT("Survey Scanner: crafted.");
	}
	else if (Ferrite >= 3)
	{
		Status = FString::Printf(TEXT("Have %d Ferrite Shard (need 3). Press Craft near a workbench."), Ferrite);
	}
	else
	{
		Status = FString::Printf(TEXT("Need 3 Ferrite Shard (have %d). Harvest a deposit with E first."), Ferrite);
	}
	StatusText->SetText(FText::FromString(Status));

	if (CraftButton)
	{
		// Enabled when affordable and not owned; whether a workbench is actually in reach is decided
		// by the server (it finds the nearest one), exactly like an E interaction.
		CraftButton->SetIsEnabled(Character && !bOwned && Ferrite >= 3);
	}
}

void ULFCraftingWidget::OnCraftClicked()
{
	if (ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()))
	{
		Character->RequestCraftScanner();
	}
}

void ULFCraftingWidget::OnCloseClicked()
{
	SetPanelOpen(false);
}
