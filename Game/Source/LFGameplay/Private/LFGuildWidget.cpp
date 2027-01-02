#include "LFGuildWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "LFPlayerController.h"
#include "LFWidgetStyle.h"
#include "LFPersistenceComponent.h"
#include "LivingFrontierCharacter.h"
#include "Misc/Guid.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	TSharedPtr<FJsonObject> GuildParseRootObject(const FString& Json)
	{
		if (Json.IsEmpty())
		{
			return nullptr;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return nullptr;
		}
		return Root;
	}

	FString GuildStringField(const FJsonObject& Object, const TCHAR* Field)
	{
		FString Value;
		Object.TryGetStringField(Field, Value);
		return Value;
	}

	int32 GuildIntField(const FJsonObject& Object, const TCHAR* Field, int32 Default)
	{
		double Number = 0.0;
		if (Object.TryGetNumberField(Field, Number))
		{
			return FMath::RoundToInt(Number);
		}
		return Default;
	}

	bool GuildBoolField(const FJsonObject& Object, const TCHAR* Field, bool Default)
	{
		bool Value = Default;
		Object.TryGetBoolField(Field, Value);
		return Value;
	}

	FString GuildSerializeJsonObject(const TSharedPtr<FJsonObject>& Payload)
	{
		// Condensed writer: compact one-line payloads (the pretty print policy indents with
		// newlines and tabs, which is fine for the backend but noisy for request logs).
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
		return Out;
	}

	/** True for the 2-5 char [A-Z0-9] alphabet the backend accepts for a guild tag. */
	bool IsTagChar(TCHAR Ch)
	{
		return (Ch >= TEXT('A') && Ch <= TEXT('Z')) || (Ch >= TEXT('0') && Ch <= TEXT('9'));
	}
}

void ULFGuildWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GuildRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("GuildPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("GuildBox"));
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

	auto AddInput = [this, Box](const FString& Hint) -> UEditableTextBox*
	{
		UEditableTextBox* Input = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
		Input->SetHintText(FText::FromString(Hint));
		LFApplyDarkInputStyle(Input);
		Box->AddChildToVerticalBox(Input);
		return Input;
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

	AddText(TEXT("FRONTIER GUILDS"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("G closes this panel. Guilds are stored on the backend; every change is validated there."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	StatusText = AddText(FString(), 12, FLinearColor(0.95f, 0.9f, 0.55f));

	AddText(TEXT("MY GUILD"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	MyGuildText = AddText(TEXT("Loading guild status..."), 12, FLinearColor(0.86f, 0.92f, 0.96f));

	AddText(TEXT("KICK A MEMBER (LEADER ONLY)"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	KickIndexInput = AddInput(TEXT("Member number from the MY GUILD list"));
	UButton* KickButton = AddButton(TEXT("Kick member"));
	KickButton->OnClicked.AddDynamic(this, &ULFGuildWidget::OnKickClicked);

	AddText(TEXT("CREATE OR JOIN"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	NameInput = AddInput(TEXT("Guild name (1-32 characters)"));
	TagInput = AddInput(TEXT("Tag (2-5 letters or digits, e.g. LF)"));
	UButton* CreateButton = AddButton(TEXT("Create guild"));
	CreateButton->OnClicked.AddDynamic(this, &ULFGuildWidget::OnCreateClicked);
	JoinTagInput = AddInput(TEXT("Guild tag to join (from the directory)"));
	UButton* JoinButton = AddButton(TEXT("Join guild by tag"));
	JoinButton->OnClicked.AddDynamic(this, &ULFGuildWidget::OnJoinClicked);
	UButton* LeaveButton = AddButton(TEXT("Leave my guild"));
	LeaveButton->OnClicked.AddDynamic(this, &ULFGuildWidget::OnLeaveClicked);

	AddText(TEXT("GUILD DIRECTORY"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	DirectoryText = AddText(TEXT("Loading directory..."), 11, FLinearColor(0.86f, 0.92f, 0.96f));

	UButton* RefreshButton = AddButton(TEXT("Refresh"));
	RefreshButton->OnClicked.AddDynamic(this, &ULFGuildWidget::OnRefreshClicked);
	UButton* CloseButton = AddButton(TEXT("Close (G / Esc)"));
	CloseButton->OnClicked.AddDynamic(this, &ULFGuildWidget::OnCloseClicked);

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFGuildWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		// Fresh open: drop anything still pending from an earlier session so a stale reply can
		// never overwrite the fresh state, then ask for the directory and my guild.
		PendingKinds.Reset();
		bMutationInFlight = false;
		MyMembers.Reset();
		PendingKickName.Reset();
		SetStatus(FString());
		RefreshAll();
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFGuildWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bPanelOpen)
	{
		return;
	}
	DispatchReplies();

	// Guild reads are not rate-limited (only the mutations share the economy bucket), so a slow
	// 10 s poll keeps the directory current while the panel is open.
	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() - LastRefreshTime >= 10.0)
	{
		RefreshAll();
	}
}

void ULFGuildWidget::RefreshAll()
{
	if (const UWorld* World = GetWorld())
	{
		LastRefreshTime = World->GetTimeSeconds();
	}
	SendGuildRpc(TEXT("lf_guild_list"), TEXT("{}"), TEXT("list"));
	SendGuildRpc(TEXT("lf_guild_my"), TEXT("{}"), TEXT("my"));
}

void ULFGuildWidget::SendGuildRpc(const FString& RpcId, const FString& Payload, const FString& Kind)
{
	ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer());
	if (!PC)
	{
		SetStatus(TEXT("No player controller."));
		return;
	}
	const int32 RequestId = ++NextRequestId;
	PendingKinds.Add(RequestId, Kind);
	PC->ServerBackendRpc(RequestId, RpcId, Payload);
}

void ULFGuildWidget::DispatchReplies()
{
	ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer());
	if (!PC)
	{
		return;
	}
	int32 RequestId = 0;
	bool bTransportOk = false;
	FString Json;
	while (PC->ConsumeBackendReply(RequestId, bTransportOk, Json))
	{
		FString Kind;
		if (!PendingKinds.RemoveAndCopyValue(RequestId, Kind))
		{
			continue;
		}
		HandleReply(Kind, bTransportOk, Json);
	}
}

void ULFGuildWidget::HandleReply(const FString& Kind, bool bTransportOk, const FString& Json)
{
	FString Message;
	const bool bOk = ParseGuildReply(Json, bTransportOk, Message);

	if (Kind == TEXT("list"))
	{
		if (!bOk)
		{
			if (DirectoryText)
			{
				DirectoryText->SetText(FText::FromString(FString::Printf(TEXT("Directory unavailable: %s"), *Message)));
			}
			return;
		}
		TArray<FString> Lines;
		const FString Summary = ParseDirectory(Json, TagToGuildId, Lines);
		if (DirectoryText)
		{
			const FString Body = Lines.Num() > 0
				? Summary + TEXT("\n") + FString::Join(Lines, TEXT("\n"))
				: Summary;
			DirectoryText->SetText(FText::FromString(Body));
		}
		return;
	}

	if (Kind == TEXT("my"))
	{
		if (!bOk)
		{
			if (MyGuildText)
			{
				MyGuildText->SetText(FText::FromString(FString::Printf(TEXT("Guild status unavailable: %s"), *Message)));
			}
			return;
		}
		MyGuildId.Reset();
		MyGuildTag.Reset();
		MyMembers.Reset();
		const FString Text = ParseMyGuild(Json, MyGuildId, MyGuildTag);
		ParseMyGuildMembers(Json, MyMembers);
		if (MyGuildText)
		{
			MyGuildText->SetText(FText::FromString(Text));
		}
		return;
	}

	// Mutations: create / join / leave.
	bMutationInFlight = false;
	if (!bOk)
	{
		SetStatus(Message);
		return;
	}

	if (Kind == TEXT("create"))
	{
		SetStatus(FString::Printf(TEXT("Guild created: %s [%s]. Share the tag so others can join."),
			*GuildReplyString(Json, TEXT("name")), *GuildReplyString(Json, TEXT("tag"))));
	}
	else if (Kind == TEXT("join"))
	{
		SetStatus(GuildReplyFlag(Json, TEXT("duplicate"))
			? FString(TEXT("You are already a member of that guild."))
			: FString(TEXT("Joined the guild.")));
	}
	else if (Kind == TEXT("leave"))
	{
		if (GuildReplyFlag(Json, TEXT("disbanded")))
		{
			SetStatus(TEXT("You left the guild. It had no other members and was disbanded."));
		}
		else
		{
			const FString NewLeader = GuildReplyString(Json, TEXT("newLeaderName"));
			SetStatus(NewLeader.IsEmpty()
				? FString(TEXT("You left the guild."))
				: FString::Printf(TEXT("You left the guild. New leader: %s."), *NewLeader));
		}
	}
	else if (Kind == TEXT("kick"))
	{
		SetStatus(FString::Printf(TEXT("Kicked %s from the guild."), *PendingKickName));
		PendingKickName.Reset();
	}
	RefreshAll();
}

void ULFGuildWidget::SetStatus(const FString& Text)
{
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(Text));
	}
}

FString ULFGuildWidget::GetLocalCharacterId() const
{
	if (const ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()))
	{
		if (const ULFPersistenceComponent* Persistence = Character->GetPersistence())
		{
			return Persistence->GetCharacterId();
		}
	}
	return FString();
}

void ULFGuildWidget::OnRefreshClicked()
{
	SetStatus(TEXT("Refreshing..."));
	RefreshAll();
}

void ULFGuildWidget::OnCloseClicked()
{
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->CloseGuild();
	}
}

void ULFGuildWidget::OnCreateClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	const FString Name = SanitizeGuildName(NameInput ? NameInput->GetText().ToString() : FString());
	const FString Tag = NormalizeGuildTag(TagInput ? TagInput->GetText().ToString() : FString());
	if (Name.IsEmpty())
	{
		SetStatus(TEXT("Enter a guild name of 1-32 characters."));
		return;
	}
	if (Tag.IsEmpty())
	{
		SetStatus(TEXT("Enter a tag of 2-5 letters or digits (e.g. LF)."));
		return;
	}
	// No local character-id check: the client copy of the persistence component never knows this
	// character's backend id (the server owns the Nakama session), so it is empty on remote
	// clients. ServerBackendRpc overwrites characterId with the server-side value before the
	// backend call, and answers not_ready while the character is still loading.
	const FString CharacterId = GetLocalCharacterId();
	const FString GuildId = MakeGuildId(Tag, FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(12));
	bMutationInFlight = true;
	SetStatus(TEXT("Creating guild..."));
	SendGuildRpc(TEXT("lf_guild_create"), BuildCreatePayload(GuildId, Name, Tag, CharacterId), TEXT("create"));
}

void ULFGuildWidget::OnJoinClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	const FString Tag = NormalizeGuildTag(JoinTagInput ? JoinTagInput->GetText().ToString() : FString());
	if (Tag.IsEmpty())
	{
		SetStatus(TEXT("Enter the 2-5 character tag of the guild to join."));
		return;
	}
	const FString* GuildId = TagToGuildId.Find(Tag);
	if (!GuildId)
	{
		SetStatus(FString::Printf(TEXT("No guild with tag %s in the directory - press Refresh."), *Tag));
		return;
	}
	// characterId may be empty on a remote client; the server overwrites it (see OnCreateClicked).
	const FString CharacterId = GetLocalCharacterId();
	bMutationInFlight = true;
	SetStatus(FString::Printf(TEXT("Joining %s..."), *Tag));
	SendGuildRpc(TEXT("lf_guild_join"), BuildJoinPayload(*GuildId, CharacterId), TEXT("join"));
}

void ULFGuildWidget::OnLeaveClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	if (MyGuildId.IsEmpty())
	{
		SetStatus(TEXT("You are not in a guild."));
		return;
	}
	bMutationInFlight = true;
	SetStatus(TEXT("Leaving guild..."));
	SendGuildRpc(TEXT("lf_guild_leave"), BuildLeavePayload(MyGuildId), TEXT("leave"));
}

void ULFGuildWidget::OnKickClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	if (MyGuildId.IsEmpty())
	{
		SetStatus(TEXT("You are not in a guild."));
		return;
	}
	const int32 Index = ParseMemberNumber(KickIndexInput ? KickIndexInput->GetText().ToString() : FString(), MyMembers.Num());
	if (Index < 1 || !MyMembers.IsValidIndex(Index - 1))
	{
		SetStatus(TEXT("Enter the number of a member from the MY GUILD list."));
		return;
	}
	const FMember& Member = MyMembers[Index - 1];
	if (Member.Role == TEXT("leader"))
	{
		SetStatus(TEXT("The guild leader cannot be kicked - use Leave my guild instead."));
		return;
	}
	if (Member.UserId.IsEmpty())
	{
		SetStatus(TEXT("That member has no account id on record - press Refresh and try again."));
		return;
	}
	bMutationInFlight = true;
	PendingKickName = Member.Name;
	SetStatus(FString::Printf(TEXT("Kicking %s..."), *Member.Name));
	SendGuildRpc(TEXT("lf_guild_kick"), BuildKickPayload(MyGuildId, Member.UserId), TEXT("kick"));
}

// ---------------------------------------------------------------------------------------------
// Pure helpers (also exercised by the LivingFrontier.Social.GuildWidgetHelpers automation test)
// ---------------------------------------------------------------------------------------------

FString ULFGuildWidget::SanitizeGuildName(const FString& Raw)
{
	// Mirrors the backend's normalizeGuildText: control characters become spaces, whitespace is
	// collapsed and trimmed, and the result must be 1-32 characters.
	FString Out;
	Out.Reserve(Raw.Len());
	bool bPrevSpace = true;
	for (const TCHAR Ch : Raw)
	{
		const bool bControl = Ch < 32 || Ch == 127;
		const bool bSpace = bControl || FChar::IsWhitespace(Ch);
		if (bSpace)
		{
			if (!bPrevSpace)
			{
				Out.AppendChar(TEXT(' '));
				bPrevSpace = true;
			}
		}
		else
		{
			Out.AppendChar(Ch);
			bPrevSpace = false;
		}
	}
	Out.TrimStartAndEndInline();
	if (Out.Len() < 1 || Out.Len() > 32)
	{
		return FString();
	}
	return Out;
}

FString ULFGuildWidget::NormalizeGuildTag(const FString& Raw)
{
	FString Tag = Raw.TrimStartAndEnd().ToUpper();
	if (Tag.Len() < 2 || Tag.Len() > 5)
	{
		return FString();
	}
	for (const TCHAR Ch : Tag)
	{
		if (!IsTagChar(Ch))
		{
			return FString();
		}
	}
	return Tag;
}

FString ULFGuildWidget::MakeGuildId(const FString& Tag, const FString& GuidDigits)
{
	FString Hex;
	for (const TCHAR Ch : GuidDigits)
	{
		if ((Ch >= TEXT('0') && Ch <= TEXT('9')) || (Ch >= TEXT('a') && Ch <= TEXT('f')) || (Ch >= TEXT('A') && Ch <= TEXT('F')))
		{
			Hex.AppendChar(FChar::ToLower(Ch));
		}
		if (Hex.Len() >= 12)
		{
			break;
		}
	}
	return FString::Printf(TEXT("gld_%s_%s"), *Tag, *Hex);
}

FString ULFGuildWidget::ParseDirectory(const FString& Json, TMap<FString, FString>& OutTagToId, TArray<FString>& OutLines)
{
	OutTagToId.Reset();
	OutLines.Reset();
	const TSharedPtr<FJsonObject> Root = GuildParseRootObject(Json);
	if (!Root.IsValid())
	{
		return TEXT("Directory unavailable (bad reply).");
	}
	const TArray<TSharedPtr<FJsonValue>>* Guilds = nullptr;
	if (!Root->TryGetArrayField(TEXT("guilds"), Guilds) || !Guilds || Guilds->Num() == 0)
	{
		return TEXT("No guilds yet - create the first one.");
	}
	for (const TSharedPtr<FJsonValue>& Value : *Guilds)
	{
		const TSharedPtr<FJsonObject>* Guild = nullptr;
		if (!Value.IsValid() || !Value->TryGetObject(Guild) || !Guild || !Guild->IsValid())
		{
			continue;
		}
		const FString Tag = GuildStringField(**Guild, TEXT("tag"));
		const FString GuildId = GuildStringField(**Guild, TEXT("guildId"));
		const FString Name = GuildStringField(**Guild, TEXT("name"));
		const FString Leader = GuildStringField(**Guild, TEXT("leaderName"));
		const int32 MemberCount = GuildIntField(**Guild, TEXT("memberCount"), 0);
		const int32 MaxMembers = GuildIntField(**Guild, TEXT("maxMembers"), 16);
		if (Tag.IsEmpty() || GuildId.IsEmpty())
		{
			continue;
		}
		OutTagToId.Add(Tag, GuildId);
		OutLines.Add(FString::Printf(TEXT("[%s] %s - leader %s - %d/%d members"), *Tag, *Name, *Leader, MemberCount, MaxMembers));
	}
	if (OutLines.Num() == 0)
	{
		return TEXT("No guilds yet - create the first one.");
	}
	const int32 Total = GuildIntField(*Root, TEXT("total"), OutLines.Num());
	return FString::Printf(TEXT("%d guild(s) on record:"), FMath::Max(Total, OutLines.Num()));
}

FString ULFGuildWidget::ParseMyGuild(const FString& Json, FString& OutGuildId, FString& OutTag)
{
	OutGuildId.Reset();
	OutTag.Reset();
	const TSharedPtr<FJsonObject> Root = GuildParseRootObject(Json);
	if (!Root.IsValid())
	{
		return TEXT("Guild status unavailable (bad reply).");
	}
	if (!GuildBoolField(*Root, TEXT("inGuild"), false))
	{
		return TEXT("Not in a guild. Create one below or join one from the directory.");
	}
	const TSharedPtr<FJsonObject>* Guild = nullptr;
	if (!Root->TryGetObjectField(TEXT("guild"), Guild) || !Guild || !Guild->IsValid())
	{
		return TEXT("Not in a guild.");
	}
	const FJsonObject& G = **Guild;
	const FString GuildId = GuildStringField(G, TEXT("guildId"));
	const FString Tag = GuildStringField(G, TEXT("tag"));
	const FString Name = GuildStringField(G, TEXT("name"));
	const FString Leader = GuildStringField(G, TEXT("leaderName"));
	const int32 MaxMembers = GuildIntField(G, TEXT("maxMembers"), 16);
	const TArray<TSharedPtr<FJsonValue>>* Members = nullptr;
	G.TryGetArrayField(TEXT("members"), Members);
	const int32 MemberCount = GuildIntField(G, TEXT("memberCount"), Members ? Members->Num() : 0);
	OutGuildId = GuildId;
	OutTag = Tag;

	FString Text = FString::Printf(TEXT("%s [%s]  -  leader %s  -  %d / %d members"),
		*Name, *Tag, *Leader, MemberCount, MaxMembers);
	if (Members)
	{
		// Numbered so the KICK A MEMBER field can name a row (same order as ParseMyGuildMembers).
		int32 MemberNumber = 0;
		for (const TSharedPtr<FJsonValue>& Value : *Members)
		{
			const TSharedPtr<FJsonObject>* Member = nullptr;
			if (!Value.IsValid() || !Value->TryGetObject(Member) || !Member || !Member->IsValid())
			{
				continue;
			}
			++MemberNumber;
			Text += FString::Printf(TEXT("\n   %d. %s  (%s)"), MemberNumber,
				*GuildStringField(**Member, TEXT("name")), *GuildStringField(**Member, TEXT("role")));
		}
	}
	return Text;
}

void ULFGuildWidget::ParseMyGuildMembers(const FString& Json, TArray<FMember>& OutMembers)
{
	OutMembers.Reset();
	const TSharedPtr<FJsonObject> Root = GuildParseRootObject(Json);
	if (!Root.IsValid() || !GuildBoolField(*Root, TEXT("inGuild"), false))
	{
		return;
	}
	const TSharedPtr<FJsonObject>* Guild = nullptr;
	if (!Root->TryGetObjectField(TEXT("guild"), Guild) || !Guild || !Guild->IsValid())
	{
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* Members = nullptr;
	if (!(*Guild)->TryGetArrayField(TEXT("members"), Members) || !Members)
	{
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *Members)
	{
		const TSharedPtr<FJsonObject>* Member = nullptr;
		if (!Value.IsValid() || !Value->TryGetObject(Member) || !Member || !Member->IsValid())
		{
			continue;
		}
		FMember Row;
		Row.UserId = GuildStringField(**Member, TEXT("userId"));
		Row.Name = GuildStringField(**Member, TEXT("name"));
		Row.Role = GuildStringField(**Member, TEXT("role"));
		OutMembers.Add(Row);
	}
}

int32 ULFGuildWidget::ParseMemberNumber(const FString& Raw, int32 Count)
{
	const FString Trimmed = Raw.TrimStartAndEnd();
	if (Trimmed.IsEmpty() || Count < 1)
	{
		return -1;
	}
	for (const TCHAR Ch : Trimmed)
	{
		if (Ch < TEXT('0') || Ch > TEXT('9'))
		{
			return -1;
		}
	}
	int64 Value = 0;
	for (const TCHAR Ch : Trimmed)
	{
		Value = Value * 10 + (Ch - TEXT('0'));
		if (Value > Count)
		{
			return -1;
		}
	}
	return Value >= 1 ? static_cast<int32>(Value) : -1;
}

FString ULFGuildWidget::BuildKickPayload(const FString& GuildId, const FString& TargetUserId)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("guildId"), GuildId);
	Payload->SetStringField(TEXT("targetUserId"), TargetUserId);
	return GuildSerializeJsonObject(Payload);
}

bool ULFGuildWidget::ParseGuildReply(const FString& Json, bool bTransportOk, FString& OutMessage)
{
	if (!bTransportOk)
	{
		OutMessage = TEXT("Could not reach the backend.");
		return false;
	}
	const TSharedPtr<FJsonObject> Root = GuildParseRootObject(Json);
	if (!Root.IsValid())
	{
		OutMessage = TEXT("The backend returned an unreadable reply.");
		return false;
	}
	if (GuildBoolField(*Root, TEXT("ok"), false))
	{
		OutMessage.Reset();
		return true;
	}
	const FString Error = GuildStringField(*Root, TEXT("error"));
	const FString Message = GuildStringField(*Root, TEXT("message"));
	OutMessage = Error.IsEmpty()
		? (Message.IsEmpty() ? FString(TEXT("request refused")) : Message)
		: (Message.IsEmpty() ? Error : Error + TEXT(": ") + Message);
	return false;
}

bool ULFGuildWidget::GuildReplyFlag(const FString& Json, const TCHAR* Field)
{
	const TSharedPtr<FJsonObject> Root = GuildParseRootObject(Json);
	return Root.IsValid() && GuildBoolField(*Root, Field, false);
}

FString ULFGuildWidget::GuildReplyString(const FString& Json, const TCHAR* Field)
{
	const TSharedPtr<FJsonObject> Root = GuildParseRootObject(Json);
	return Root.IsValid() ? GuildStringField(*Root, Field) : FString();
}

FString ULFGuildWidget::BuildCreatePayload(const FString& GuildId, const FString& Name, const FString& Tag, const FString& CharacterId)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("guildId"), GuildId);
	Payload->SetStringField(TEXT("name"), Name);
	Payload->SetStringField(TEXT("tag"), Tag);
	Payload->SetStringField(TEXT("characterId"), CharacterId);
	return GuildSerializeJsonObject(Payload);
}

FString ULFGuildWidget::BuildJoinPayload(const FString& GuildId, const FString& CharacterId)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("guildId"), GuildId);
	Payload->SetStringField(TEXT("characterId"), CharacterId);
	return GuildSerializeJsonObject(Payload);
}

FString ULFGuildWidget::BuildLeavePayload(const FString& GuildId)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("guildId"), GuildId);
	return GuildSerializeJsonObject(Payload);
}

void ULFGuildWidget::ProbeRunAction(const FString& Action, const FString& Arg1, const FString& Arg2)
{
	if (Action == TEXT("create"))
	{
		if (NameInput) { NameInput->SetText(FText::FromString(Arg1)); }
		if (TagInput) { TagInput->SetText(FText::FromString(Arg2)); }
		OnCreateClicked();
	}
	else if (Action == TEXT("join"))
	{
		if (JoinTagInput) { JoinTagInput->SetText(FText::FromString(Arg1)); }
		OnJoinClicked();
	}
	else if (Action == TEXT("leave"))
	{
		OnLeaveClicked();
	}
	else if (Action == TEXT("kick"))
	{
		if (KickIndexInput) { KickIndexInput->SetText(FText::FromString(Arg1)); }
		OnKickClicked();
	}
	else if (Action == TEXT("refresh"))
	{
		OnRefreshClicked();
	}
}

void ULFGuildWidget::ProbePumpReplies()
{
	DispatchReplies();
}

FString ULFGuildWidget::ProbeGetStatus() const
{
	return StatusText ? StatusText->GetText().ToString() : FString();
}

FString ULFGuildWidget::ProbeGetMyGuildText() const
{
	return MyGuildText ? MyGuildText->GetText().ToString() : FString();
}
