#include "LFCraftingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "LivingFrontierCharacter.h"

void ULFCraftingWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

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

	auto AddButton = [this, Box](const FString& Label, UTextBlock** OutLabel = nullptr) -> UButton*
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
		if (OutLabel)
		{
			*OutLabel = LabelBlock;
		}
		return Button;
	};

	AddText(TEXT("WORKBENCH / CRAFTING"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("C closes this panel. You must be within reach of a workbench to craft."), 10, FLinearColor(0.6f, 0.7f, 0.75f));

	AddText(TEXT("RECIPES"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	AddText(TEXT("Survey Scanner  -  3 x Ferrite Shard"), 13, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("Extends the interact/scan reach from 3.5 m to 6.5 m. One-time craft."), 11, FLinearColor(0.78f, 0.83f, 0.88f));
	AddText(TEXT("Field Medkit  -  2 x Ferrite Shard"), 13, FLinearColor(0.86f, 0.92f, 0.96f));
	AddText(TEXT("Heals 40 health when used (H). Stacks up to 5."), 11, FLinearColor(0.78f, 0.83f, 0.88f));
	// Where else to get these items: the two supply kiosks by the workbench (credits -> items).
	AddText(TEXT("Supply kiosks by the workbench: Field Medkit 30 credits, Ferrite cache 5 for 20 credits (Interact E)."), 11, FLinearColor(0.78f, 0.83f, 0.88f));

	StatusText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));

	UTextBlock* CraftLabelRaw = nullptr;
	CraftButton = AddButton(TEXT("Craft Survey Scanner"), &CraftLabelRaw);
	CraftLabel = CraftLabelRaw;
	CraftButton->OnClicked.AddDynamic(this, &ULFCraftingWidget::OnCraftClicked);
	MedkitStatusText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));
	UTextBlock* MedkitLabelRaw = nullptr;
	MedkitButton = AddButton(TEXT("Craft Field Medkit"), &MedkitLabelRaw);
	MedkitLabel = MedkitLabelRaw;
	MedkitButton->OnClicked.AddDynamic(this, &ULFCraftingWidget::OnMedkitClicked);

	// Disabled Slate buttons fade the whole button to 50% (ESlateDrawEffect::DisabledEffect),
	// which turned the dark label into unreadable grey-on-grey (T-215 visual review). Give the
	// disabled state an explicit dark brush: Disabled.DrawAs != NoDrawType also stops the fade,
	// so the pale label set in Refresh() stays legible.
	auto SetDarkDisabledStyle = [](UButton* Button)
	{
		if (!Button)
		{
			return;
		}
		FButtonStyle Style = Button->GetStyle();
		FSlateBrush DisabledBrush = Style.Disabled;
		DisabledBrush.DrawAs = ESlateBrushDrawType::Box;
		DisabledBrush.TintColor = FSlateColor(FLinearColor(0.03f, 0.04f, 0.05f, 0.95f));
		Style.SetDisabled(DisabledBrush);
		Button->SetStyle(Style);
	};
	SetDarkDisabledStyle(CraftButton);
	SetDarkDisabledStyle(MedkitButton);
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
		const bool bCraftEnabled = Character && !bOwned && Ferrite >= 3;
		CraftButton->SetIsEnabled(bCraftEnabled);
		// A disabled Slate button draws a mid-grey brush; the dark label used for the enabled state
		// read as unreadable grey-on-grey in the T-215 visual review, so flip it to a pale label.
		if (CraftLabel)
		{
			CraftLabel->SetColorAndOpacity(FSlateColor(bCraftEnabled ? FLinearColor(0.02f, 0.03f, 0.04f) : FLinearColor(1.f, 1.f, 1.f)));
		}
	}

	const int32 Medkits = Character ? Character->GetResourceCount(FName(TEXT("Medkit"))) : 0;
	if (MedkitStatusText)
	{
		FString MedkitStatus;
		if (!Character)
		{
			MedkitStatus = TEXT("No local character yet.");
		}
		else if (Medkits >= 5)
		{
			MedkitStatus = TEXT("Field Medkit: carrying the maximum (5). Press H to use one.");
		}
		else if (Ferrite >= 2)
		{
			MedkitStatus = FString::Printf(TEXT("Carrying %d Field Medkit(s); 2 Ferrite Shard per Medkit. Press Craft near a workbench; H uses one."), Medkits);
		}
		else
		{
			MedkitStatus = FString::Printf(TEXT("Carrying %d Field Medkit(s); need 2 Ferrite Shard for another (have %d). H uses one."), Medkits, Ferrite);
		}
		MedkitStatusText->SetText(FText::FromString(MedkitStatus));
	}
	if (MedkitButton)
	{
		const bool bMedkitEnabled = Character && Medkits < 5 && Ferrite >= 2;
		MedkitButton->SetIsEnabled(bMedkitEnabled);
		if (MedkitLabel)
		{
			MedkitLabel->SetColorAndOpacity(FSlateColor(bMedkitEnabled ? FLinearColor(0.02f, 0.03f, 0.04f) : FLinearColor(1.f, 1.f, 1.f)));
		}
	}
}

void ULFCraftingWidget::OnCraftClicked()
{
	if (ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()))
	{
		Character->RequestCraftScanner();
	}
}

void ULFCraftingWidget::OnMedkitClicked()
{
	if (ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()))
	{
		Character->RequestCraftMedkit();
	}
}

void ULFCraftingWidget::OnCloseClicked()
{
	SetPanelOpen(false);
}
