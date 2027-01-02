#include "LFChatWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "LFChatRelay.h"
#include "LFWidgetStyle.h"
#include "LivingFrontierCharacter.h"
#include "Misc/ConfigCacheIni.h"

void ULFChatWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	LoadMutedSpeakersFromConfig();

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
	LFApplyFramedGlassPanel(WidgetTree, Root, Panel);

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
	LFApplyDarkInputStyle(InputBox);
	Box->AddChildToVerticalBox(InputBox);
	InputBox->OnTextCommitted.AddDynamic(this, &ULFChatWidget::OnTextCommitted);

	// One short line: the previous hint was ~185 characters and wrapped under the panel edge at
	// 1280x720 (T-215 visual review). /help still lists the full command set.
	HintText = AddText(TEXT("Enter send - Esc leave - /tell <name> <msg> - /help"), 10, FLinearColor(0.55f, 0.64f, 0.70f));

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

	// Private messages are routed by the server to one recipient. The recipient is resolved by
	// display name there, never by a player index chosen on this client.
	FString TellTarget;
	FString TellMessage;
	FString TellError;
	if (ULFChatWidget::ParseTellCommand(Typed, TellTarget, TellMessage, TellError))
	{
		if (TellError.IsEmpty())
		{
			SendPrivateMessage(TellTarget, TellMessage);
		}
		else
		{
			LocalNotice = TellError;
			RefreshTranscript();
		}
		return;
	}

	FString ReplyTarget;
	FString ReplyMessage;
	FString ReplyError;
	if (ULFChatWidget::ParseReplyCommand(Typed, LastPrivateTarget, ReplyTarget, ReplyMessage, ReplyError))
	{
		if (ReplyError.IsEmpty())
		{
			SendPrivateMessage(ReplyTarget, ReplyMessage);
		}
		else
		{
			LocalNotice = ReplyError;
			RefreshTranscript();
		}
		return;
	}

	// Lines starting with "/" are local chat commands (mute list / help). They are answered on
	// this client only and never sent to the server, so muting is a private preference that
	// cannot be used to spam the relay or to claim a fake system message.
	if (Typed.StartsWith(TEXT("/")))
	{
		FString Notice;
		// /who reads the replicated player controllers (same source as the social panel), so the
		// list is answered on this client without a server round-trip.
		TArray<FString> OnlineNames;
		if (const UWorld* World = GetWorld())
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				const APlayerController* PC = It->Get();
				if (!PC)
				{
					continue;
				}
				FString PlayerName = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString();
				if (PlayerName.IsEmpty() && PC->GetPawn())
				{
					PlayerName = PC->GetPawn()->GetName();
				}
				if (!PlayerName.IsEmpty())
				{
					OnlineNames.Add(PlayerName);
				}
			}
		}
		ApplyLocalCommand(Typed, MutedSpeakers, Notice, &OnlineNames);
		LocalNotice = Notice;
		SaveMutedSpeakersToConfig();
		RefreshTranscript();
		return;
	}

	// Route through the pawn so the same call serves host and client, and so the RPC carries the
	// sender's own name rather than anything this widget could invent.
	if (ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Character->Say(Typed);
	}
}

void ULFChatWidget::SendPrivateMessage(const FString& Target, const FString& Message)
{
	if (ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Character->Whisper(Target, Message);
		return;
	}
	LocalNotice = TEXT("Private message not sent: no local character.");
	RefreshTranscript();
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
	FString Text = Relay ? BuildTranscript(Relay->Lines, MutedSpeakers) : FString(TEXT("No messages yet."));
	if (PrivateLines.Num() > 0)
	{
		if (Text == TEXT("No messages yet."))
		{
			Text.Reset();
		}
		if (!Text.IsEmpty())
		{
			Text.Append(TEXT("\n"));
		}
		Text.Append(FString::Join(PrivateLines, TEXT("\n")));
	}
	if (!LocalNotice.IsEmpty())
	{
		Text = LocalNotice + TEXT("\n") + Text;
	}
	TranscriptText->SetText(FText::FromString(Text));
}

bool ULFChatWidget::ApplyLocalCommand(const FString& Typed, TSet<FString>& InOutMutedSpeakers, FString& OutNotice,
	const TArray<FString>* OnlineNames)
{
	const FString Line = Typed.TrimStartAndEnd();
	if (!Line.StartsWith(TEXT("/")))
	{
		return false;
	}

	// FString::Split leaves its out-parameters untouched when the separator is absent, so seed
	// Command with the whole body: "/muted" and "/help" have no argument and must still parse.
	const FString Body = Line.Mid(1);
	FString Command = Body;
	FString Argument;
	Body.Split(TEXT(" "), &Command, &Argument);
	Command = Command.ToLower();
	Argument = Argument.TrimStartAndEnd();
	// Quoted names let a player mute a display name that contains spaces.
	if (Argument.Len() >= 2 && Argument.StartsWith(TEXT("\"")) && Argument.EndsWith(TEXT("\"")))
	{
		Argument = Argument.Mid(1, Argument.Len() - 2).TrimStartAndEnd();
	}
	const FString Key = Argument.ToLower();

	if (Command == TEXT("mute"))
	{
		if (Argument.IsEmpty())
		{
			OutNotice = TEXT("Usage: /mute <player name>");
		}
		else if (Key == TEXT("frontier"))
		{
			OutNotice = TEXT("FRONTIER announcements cannot be muted.");
		}
		else
		{
			InOutMutedSpeakers.Add(Key);
			OutNotice = FString::Printf(TEXT("Muted %s on this client. Their messages are hidden from your chat panel; /unmute %s restores them."), *Argument, *Argument);
		}
		return true;
	}
	if (Command == TEXT("unmute"))
	{
		if (Argument.IsEmpty())
		{
			OutNotice = TEXT("Usage: /unmute <player name>");
		}
		else if (InOutMutedSpeakers.Remove(Key) > 0)
		{
			OutNotice = FString::Printf(TEXT("Unmuted %s."), *Argument);
		}
		else
		{
			OutNotice = FString::Printf(TEXT("%s is not muted."), *Argument);
		}
		return true;
	}
	if (Command == TEXT("muted"))
	{
		if (InOutMutedSpeakers.Num() == 0)
		{
			OutNotice = TEXT("No players are muted.");
		}
		else
		{
			TArray<FString> Names;
			Names.Reserve(InOutMutedSpeakers.Num());
			for (const FString& Name : InOutMutedSpeakers)
			{
				Names.Add(Name);
			}
			Names.Sort();
			OutNotice = FString::Printf(TEXT("Muted (%d): %s"), Names.Num(), *FString::Join(Names, TEXT(", ")));
		}
		return true;
	}
	if (Command == TEXT("who"))
	{
		OutNotice = OnlineNames ? FormatWhoLine(*OnlineNames) : FString(TEXT("The online list is not available."));
		return true;
	}
	if (Command == TEXT("help"))
	{
		OutNotice = TEXT("Local commands: /who lists the players in this session, /tell <name> <message> sends a private message (quote names with spaces), /reply <message> (or /r) answers the last private counterparty, /mute <name> hides a player's lines on this client, /unmute <name> restores them, /muted lists them, /help shows this. Any other text is sent to everyone.");
		return true;
	}
	OutNotice = FString::Printf(TEXT("Unknown command /%s. Try /help."), *Command);
	return true;
}

FString ULFChatWidget::FormatWhoLine(const TArray<FString>& Names)
{
	TArray<FString> Clean;
	for (const FString& Name : Names)
	{
		const FString Trimmed = Name.TrimStartAndEnd();
		if (!Trimmed.IsEmpty())
		{
			Clean.AddUnique(Trimmed);
		}
	}
	Clean.Sort();
	if (Clean.Num() == 0)
	{
		return TEXT("No players online.");
	}
	return FString::Printf(TEXT("Online (%d): %s"), Clean.Num(), *FString::Join(Clean, TEXT(", ")));
}

bool ULFChatWidget::ParseTellCommand(const FString& Typed, FString& OutTarget, FString& OutMessage, FString& OutError)
{
	const FString Line = Typed.TrimStartAndEnd();
	if (!Line.StartsWith(TEXT("/")))
	{
		return false;
	}
	const FString Body = Line.Mid(1);
	FString Command = Body;
	FString Rest;
	Body.Split(TEXT(" "), &Command, &Rest);
	Command = Command.ToLower();
	if (Command != TEXT("tell") && Command != TEXT("whisper") && Command != TEXT("w"))
	{
		return false;
	}
	OutTarget.Reset();
	OutMessage.Reset();
	OutError.Reset();
	const FString Usage = TEXT("Usage: /tell <player name> <message>  (quote names with spaces)");
	Rest = Rest.TrimStartAndEnd();
	if (Rest.IsEmpty())
	{
		OutError = Usage;
		return true;
	}
	if (Rest.StartsWith(TEXT("\"")))
	{
		const int32 Closing = Rest.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, 1);
		if (Closing == INDEX_NONE)
		{
			OutError = Usage;
			return true;
		}
		OutTarget = Rest.Mid(1, Closing - 1).TrimStartAndEnd();
		OutMessage = Rest.Mid(Closing + 1).TrimStartAndEnd();
	}
	else
	{
		if (!Rest.Split(TEXT(" "), &OutTarget, &OutMessage))
		{
			OutTarget.Reset();
			OutMessage.Reset();
			OutError = Usage;
			return true;
		}
		OutTarget = OutTarget.TrimStartAndEnd();
		OutMessage = OutMessage.TrimStartAndEnd();
	}
	if (OutTarget.IsEmpty() || OutMessage.IsEmpty())
	{
		OutTarget.Reset();
		OutMessage.Reset();
		OutError = Usage;
	}
	else if (OutTarget.Len() > ALFChatRelay::MaxTargetNameLength)
	{
		OutTarget.Reset();
		OutMessage.Reset();
		OutError = FString::Printf(TEXT("Recipient name is too long (limit %d characters)."), ALFChatRelay::MaxTargetNameLength);
	}
	else if (OutMessage.Len() > ALFChatRelay::MaxMessageLength)
	{
		OutTarget.Reset();
		OutMessage.Reset();
		OutError = FString::Printf(TEXT("Private message is too long (limit %d characters)."), ALFChatRelay::MaxMessageLength);
	}
	return true;
}

bool ULFChatWidget::ParseReplyCommand(const FString& Typed, const FString& LastTarget, FString& OutTarget, FString& OutMessage, FString& OutError)
{
	const FString Line = Typed.TrimStartAndEnd();
	if (!Line.StartsWith(TEXT("/")))
	{
		return false;
	}
	const FString Body = Line.Mid(1);
	FString Command = Body;
	FString Rest;
	Body.Split(TEXT(" "), &Command, &Rest);
	Command = Command.ToLower();
	if (Command != TEXT("reply") && Command != TEXT("r"))
	{
		return false;
	}
	OutTarget.Reset();
	OutMessage.Reset();
	OutError.Reset();
	const FString Target = LastTarget.TrimStartAndEnd();
	if (Target.IsEmpty())
	{
		OutError = TEXT("No recent private conversation. Use /tell <name> <message>.");
		return true;
	}
	Rest = Rest.TrimStartAndEnd();
	if (Rest.IsEmpty())
	{
		OutError = TEXT("Usage: /reply <message>");
		return true;
	}
	if (Target.Len() > ALFChatRelay::MaxTargetNameLength)
	{
		OutError = FString::Printf(TEXT("Recipient name is too long (limit %d characters)."), ALFChatRelay::MaxTargetNameLength);
		return true;
	}
	if (Rest.Len() > ALFChatRelay::MaxMessageLength)
	{
		OutError = FString::Printf(TEXT("Private message is too long (limit %d characters)."), ALFChatRelay::MaxMessageLength);
		return true;
	}
	OutTarget = Target;
	OutMessage = Rest;
	return true;
}

FString ULFChatWidget::FormatPrivateLine(const FString& OtherName, const FString& Text, bool bOutgoing)
{
	return bOutgoing
		? FString::Printf(TEXT("[PM] you -> %s: %s"), *OtherName, *Text)
		: FString::Printf(TEXT("[PM] %s -> you: %s"), *OtherName, *Text);
}

bool ULFChatWidget::ReceivePrivateMessage(const FString& OtherName, const FString& Text, bool bOutgoing)
{
	if (!bOutgoing && MutedSpeakers.Contains(OtherName.ToLower()))
	{
		return false;
	}
	LastPrivateTarget = OtherName;
	PrivateLines.Add(FormatPrivateLine(OtherName, Text, bOutgoing));
	while (PrivateLines.Num() > MaxPrivateLines)
	{
		PrivateLines.RemoveAt(0);
	}
	RefreshTranscript();
	return true;
}

void ULFChatWidget::ReceivePrivateNotice(const FString& Notice)
{
	LocalNotice = FString::Printf(TEXT("[PM] %s"), *Notice);
	RefreshTranscript();
}

bool ULFChatWidget::HasPrivateLineContaining(const FString& Fragment) const
{
	if (Fragment.IsEmpty())
	{
		return false;
	}
	for (const FString& Line : PrivateLines)
	{
		if (Line.Contains(Fragment))
		{
			return true;
		}
	}
	return false;
}

FString ULFChatWidget::BuildTranscript(const TArray<FLFChatLine>& Lines, const TSet<FString>& InMutedSpeakers)
{
	if (Lines.Num() == 0)
	{
		return TEXT("No messages yet.");
	}
	FString Joined;
	for (const FLFChatLine& Line : Lines)
	{
		// World announcements (speaker FRONTIER) are never hidden: losing an event warning is worse
		// than reading a line the player asked to hide.
		const bool bSystem = Line.Speaker.Equals(TEXT("FRONTIER"), ESearchCase::IgnoreCase);
		if (!bSystem && InMutedSpeakers.Contains(Line.Speaker.ToLower()))
		{
			continue;
		}
		if (!Joined.IsEmpty())
		{
			Joined.Append(TEXT("\n"));
		}
		Joined.Append(FString::Printf(TEXT("%s: %s"), *Line.Speaker, *Line.Text));
	}
	if (Joined.IsEmpty())
	{
		return TEXT("Every recent message is hidden by a local mute. Use /unmute <name> to restore them.");
	}
	return Joined;
}

FString ULFChatWidget::SerializeMutedSpeakers(const TSet<FString>& InMutedSpeakers)
{
	TArray<FString> Names;
	Names.Reserve(InMutedSpeakers.Num());
	for (const FString& Name : InMutedSpeakers)
	{
		const FString Trimmed = Name.TrimStartAndEnd().Left(40);
		if (!Trimmed.IsEmpty() && !Trimmed.Equals(TEXT("FRONTIER"), ESearchCase::IgnoreCase))
		{
			Names.AddUnique(Trimmed.ToLower());
		}
	}
	Names.Sort();
	return FString::Join(Names, TEXT("\n"));
}

void ULFChatWidget::ParseMutedSpeakers(const FString& Stored, TSet<FString>& OutMutedSpeakers)
{
	OutMutedSpeakers.Reset();
	TArray<FString> Lines;
	Stored.ParseIntoArrayLines(Lines, true);
	for (const FString& Raw : Lines)
	{
		const FString Name = Raw.TrimStartAndEnd().Left(40).ToLower();
		if (!Name.IsEmpty() && Name != TEXT("frontier"))
		{
			OutMutedSpeakers.Add(Name);
		}
	}
}

void ULFChatWidget::LoadMutedSpeakersFromConfig()
{
	if (!GConfig)
	{
		return;
	}
	FString Stored;
	GConfig->GetString(TEXT("LFChat"), TEXT("MutedSpeakers"), Stored, GGameUserSettingsIni);
	ParseMutedSpeakers(Stored, MutedSpeakers);
}

void ULFChatWidget::SaveMutedSpeakersToConfig() const
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetString(TEXT("LFChat"), TEXT("MutedSpeakers"), *SerializeMutedSpeakers(MutedSpeakers), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
