#include "LFChatWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "LFChatRelay.h"
#include "LivingFrontierCharacter.h"

void ULFChatWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ChatRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ChatPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.88f));
	Panel->SetPadding(FMargin(12.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		// Bottom-left, the conventional place for a chat overlay: it does not cover the crosshair
		// or the interaction prompt in the centre of the screen.
		PanelSlot->SetAnchors(FAnchors(0.f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.f, 1.f));
		PanelSlot->SetPosition(FVector2D(24.f, -24.f));
		PanelSlot->SetAutoSize(true);
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ChatBox"));
	Panel->SetContent(Box);

	auto AddText = [this, Box](const FString& Text, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetAutoWrapText(true);
		Box->AddChildToVerticalBox(Block);
		return Block;
	};

	TranscriptText = AddText(FString(), 11, FLinearColor(0.86f, 0.92f, 0.96f));

	InputBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("ChatInputBox"));
	InputBox->SetHintText(FText::FromString(TEXT("Say something, then Enter")));
	Box->AddChildToVerticalBox(InputBox);
	InputBox->OnTextCommitted.AddDynamic(this, &ULFChatWidget::OnTextCommitted);

	HintText = AddText(TEXT("Enter to send  -  Esc to leave chat"), 10, FLinearColor(0.55f, 0.64f, 0.70f));

	// A hidden panel is not constructed lazily: it stays in the viewport so the transcript is
	// already there the instant it opens, and hiding costs nothing.
	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFChatWidget::OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod != ETextCommit::OnEnter)
	{
		return;
	}
	SubmitCurrentText();
}

void ULFChatWidget::SubmitCurrentText()
{
	if (!InputBox)
	{
		return;
	}

	const FString Typed = InputBox->GetText().ToString().TrimStartAndEnd();
	InputBox->SetText(FText::GetEmpty());

	if (Typed.IsEmpty())
	{
		return;
	}

	// Route through the pawn so the same call serves host and client, and so the RPC carries the
	// sender's own name rather than anything this widget could invent.
	if (ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Character->Say(Typed);
	}
}

void ULFChatWidget::OpenChat()
{
	bChatOpen = true;
	// Visible, not HitTestInvisible: the player has to be able to click into the box as well as
	// type into it, and a non-hit-testable widget would swallow the click.
	SetVisibility(ESlateVisibility::Visible);
	if (InputBox)
	{
		InputBox->SetKeyboardFocus();
	}
	RefreshTranscript();
}

void ULFChatWidget::CloseChat()
{
	bChatOpen = false;
	if (InputBox)
	{
		InputBox->SetText(FText::GetEmpty());
	}
	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFChatWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Poll the replicated revision rather than adding an OnRep: the relay is an actor found by
	// iteration, so the widget is not bound to it at construction time and a delegate would have to
	// be re-bound whenever the relay appeared or the local player changed.
	if (const ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		if (Relay->Revision != RevisionSeen)
		{
			RevisionSeen = Relay->Revision;
			RefreshTranscript();
		}
	}
}

void ULFChatWidget::RefreshTranscript()
{
	if (!TranscriptText)
	{
		return;
	}

	const ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld());
	if (!Relay || Relay->Lines.Num() == 0)
	{
		TranscriptText->SetText(FText::FromString(TEXT("No messages yet.")));
		return;
	}

	FString Joined;
	for (const FLFChatLine& Line : Relay->Lines)
	{
		if (!Joined.IsEmpty())
		{
			Joined.Append(TEXT("\n"));
		}
		Joined.Append(FString::Printf(TEXT("%s: %s"), *Line.Speaker, *Line.Text));
	}

	TranscriptText->SetText(FText::FromString(Joined));
}
