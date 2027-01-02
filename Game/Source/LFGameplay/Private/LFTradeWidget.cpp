#include "LFTradeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "LFPlayerController.h"
#include "LFPersistenceComponent.h"
#include "LFTradeSession.h"
#include "LivingFrontierCharacter.h"
#include "LFWidgetStyle.h"

void ULFTradeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TradeRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TradePanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.94f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetOffsets(FMargin(0.f, 0.f, 0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("TradeBox"));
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

	AddText(TEXT("TRADE"), 24, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("Offers go to the nearest connected player within 25 m."), 11,
		FLinearColor(0.65f, 0.75f, 0.8f));

	HeaderText = AddText(FString(), 12, FLinearColor(0.95f, 0.9f, 0.55f));
	HeaderText->SetText(FText::FromString(TEXT("Your credits: 0")));

	AddText(TEXT("Credits you give"), 11, FLinearColor(0.8f, 0.85f, 0.9f));
	GiveBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("TradeGiveBox"));
	GiveBox->SetText(FText::FromString(TEXT("0")));
	LFApplyDarkInputStyle(GiveBox);
	Box->AddChildToVerticalBox(GiveBox);

	AddText(TEXT("Credits you request"), 11, FLinearColor(0.8f, 0.85f, 0.9f));
	RequestBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("TradeRequestBox"));
	RequestBox->SetText(FText::FromString(TEXT("0")));
	LFApplyDarkInputStyle(RequestBox);
	Box->AddChildToVerticalBox(RequestBox);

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

	UButton* OfferButton = AddButton(TEXT("Offer to nearest player"));
	OfferButton->OnClicked.AddDynamic(this, &ULFTradeWidget::OnOfferClicked);
	UButton* AcceptButton = AddButton(TEXT("Accept the current offer"));
	AcceptButton->OnClicked.AddDynamic(this, &ULFTradeWidget::OnAcceptClicked);
	UButton* CancelButton = AddButton(TEXT("Cancel the current offer"));
	CancelButton->OnClicked.AddDynamic(this, &ULFTradeWidget::OnCancelClicked);
	UButton* CloseButton = AddButton(TEXT("Close (T)"));
	CloseButton->OnClicked.AddDynamic(this, &ULFTradeWidget::OnCloseClicked);

	StatusText = AddText(FString(), 12, FLinearColor(0.8f, 0.95f, 0.85f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFTradeWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFTradeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bPanelOpen)
	{
		return;
	}

	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (Character && HeaderText)
	{
		HeaderText->SetText(FText::FromString(FString::Printf(TEXT("Your credits: %d"), Character->GetCredits())));
	}

	if (!StatusText)
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	if (!Session)
	{
		StatusText->SetText(FText::FromString(TEXT("Trading is not available in this session.")));
		return;
	}

	FString Status;
	if (!Session->bHasTrade)
	{
		Status = TEXT("No offer yet.");
	}
	else
	{
		Status = FString::Printf(TEXT("%s -> %s: give %d, request %d [%s]"),
			*Session->OffererName, *Session->PartnerName,
			Session->GiveCredits, Session->RequestCredits,
			Session->TradeStatus.IsEmpty() ? TEXT("...") : *Session->TradeStatus);
	}
	if (!Session->TradeMessage.IsEmpty())
	{
		Status += TEXT("\n") + Session->TradeMessage;
	}
	StatusText->SetText(FText::FromString(Status));
}

void ULFTradeWidget::OnOfferClicked()
{
	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	ULFPersistenceComponent* Persistence = Character ? Character->GetPersistence() : nullptr;
	if (!Persistence || !GiveBox || !RequestBox)
	{
		return;
	}

	const int32 Give = FMath::Clamp(FCString::Atoi(*GiveBox->GetText().ToString()), 0, 1000000000);
	const int32 Request = FMath::Clamp(FCString::Atoi(*RequestBox->GetText().ToString()), 0, 1000000000);
	Persistence->ServerRequestTrade(Give, Request);
}

void ULFTradeWidget::OnAcceptClicked()
{
	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (ULFPersistenceComponent* Persistence = Character ? Character->GetPersistence() : nullptr)
	{
		Persistence->ServerAcceptTrade();
	}
}

void ULFTradeWidget::OnCancelClicked()
{
	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (ULFPersistenceComponent* Persistence = Character ? Character->GetPersistence() : nullptr)
	{
		Persistence->ServerCancelTrade();
	}
}

void ULFTradeWidget::OnCloseClicked()
{
	if (ALFPlayerController* Controller = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		Controller->CloseTrade();
	}
}
