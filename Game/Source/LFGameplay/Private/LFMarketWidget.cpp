#include "LFMarketWidget.h"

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
	TSharedPtr<FJsonObject> ParseRootObject(const FString& Json)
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

	FString StringField(const FJsonObject& Object, const TCHAR* Field)
	{
		FString Value;
		Object.TryGetStringField(Field, Value);
		return Value;
	}

	int32 IntField(const FJsonObject& Object, const TCHAR* Field, int32 Default)
	{
		double Number = 0.0;
		if (Object.TryGetNumberField(Field, Number))
		{
			return FMath::RoundToInt(Number);
		}
		return Default;
	}

	bool BoolField(const FJsonObject& Object, const TCHAR* Field, bool Default)
	{
		bool Value = Default;
		Object.TryGetBoolField(Field, Value);
		return Value;
	}

	FString SerializeJsonObject(const TSharedPtr<FJsonObject>& Payload)
	{
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
		return Out;
	}

	/** Reads one listing object (publicListing() shape in Backend/nakama/index.js). */
	bool ListingFromJson(const FJsonObject& Object, ULFMarketWidget::FListing& Out)
	{
		Out.ListingId = StringField(Object, TEXT("listingId"));
		Out.SellerUserId = StringField(Object, TEXT("sellerUserId"));
		Out.ItemId = StringField(Object, TEXT("itemId"));
		Out.Count = IntField(Object, TEXT("count"), 0);
		Out.Price = IntField(Object, TEXT("price"), 0);
		Out.Status = StringField(Object, TEXT("status"));
		return !Out.ListingId.IsEmpty() && !Out.ItemId.IsEmpty();
	}
}

void ULFMarketWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MarketRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MarketPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MarketBox"));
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

	AddText(TEXT("FRONTIER EXCHANGE"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("P closes this panel. Player listings are escrowed on the backend; purchases settle in one transaction."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	StatusText = AddText(FString(), 12, FLinearColor(0.95f, 0.9f, 0.55f));
	WalletText = AddText(FString(), 12, FLinearColor(0.86f, 0.92f, 0.96f));

	AddText(TEXT("SELL AN ITEM"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	ItemInput = AddInput(TEXT("Item to sell: FerriteShard or Medkit"));
	CountInput = AddInput(TEXT("Count (1-1000000)"));
	PriceInput = AddInput(TEXT("Price in credits (1-1000000000)"));
	UButton* ListButton = AddButton(TEXT("List item for sale"));
	ListButton->OnClicked.AddDynamic(this, &ULFMarketWidget::OnListClicked);

	AddText(TEXT("BUY"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	BrowseText = AddText(TEXT("Loading listings..."), 11, FLinearColor(0.86f, 0.92f, 0.96f));
	BuyIndexInput = AddInput(TEXT("Listing number from the BUY list"));
	UButton* BuyButton = AddButton(TEXT("Buy listing"));
	BuyButton->OnClicked.AddDynamic(this, &ULFMarketWidget::OnBuyClicked);

	AddText(TEXT("MY LISTINGS"), 13, FLinearColor(0.95f, 0.9f, 0.55f));
	MyListingsText = AddText(TEXT("Loading your listings..."), 11, FLinearColor(0.86f, 0.92f, 0.96f));
	CancelIndexInput = AddInput(TEXT("Your listing number to cancel"));
	UButton* CancelButton = AddButton(TEXT("Cancel listing"));
	CancelButton->OnClicked.AddDynamic(this, &ULFMarketWidget::OnCancelClicked);

	UButton* RefreshButton = AddButton(TEXT("Refresh"));
	RefreshButton->OnClicked.AddDynamic(this, &ULFMarketWidget::OnRefreshClicked);
	UButton* CloseButton = AddButton(TEXT("Close (P / Esc)"));
	CloseButton->OnClicked.AddDynamic(this, &ULFMarketWidget::OnCloseClicked);

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFMarketWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		PendingKinds.Reset();
		bMutationInFlight = false;
		SetStatus(FString());
		UpdateWallet();
		RefreshAll();
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFMarketWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bPanelOpen)
	{
		return;
	}
	UpdateWallet();
	DispatchReplies();

	// Market reads share the account's economy rate limit (120 / 60 s across transfer, trade and
	// market), so the open panel polls lazily (30 s) instead of every few seconds.
	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() - LastRefreshTime >= 30.0)
	{
		RefreshAll();
	}
}

void ULFMarketWidget::UpdateWallet()
{
	if (!WalletText)
	{
		return;
	}
	const ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (!Character)
	{
		WalletText->SetText(FText::FromString(TEXT("No local character yet.")));
		return;
	}
	WalletText->SetText(FText::FromString(FString::Printf(
		TEXT("You: Credits %d   |   Ferrite Shard %d   |   Field Medkit %d   (listings escrow items from your pack)"),
		Character->GetCredits(),
		Character->GetResourceCount(FName(TEXT("FerriteShard"))),
		Character->GetResourceCount(FName(TEXT("Medkit"))))));
}

void ULFMarketWidget::RefreshAll()
{
	if (const UWorld* World = GetWorld())
	{
		LastRefreshTime = World->GetTimeSeconds();
	}
	SendMarketRpc(TEXT("lf_market_browse"), TEXT("{\"limit\":10}"), TEXT("browse"));
	SendMarketRpc(TEXT("lf_market_my_listings"), TEXT("{}"), TEXT("mine"));
}

void ULFMarketWidget::SendMarketRpc(const FString& RpcId, const FString& Payload, const FString& Kind)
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

void ULFMarketWidget::DispatchReplies()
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

void ULFMarketWidget::HandleReply(const FString& Kind, bool bTransportOk, const FString& Json)
{
	if (Kind == TEXT("browse"))
	{
		TArray<FListing> Rows;
		FString Text;
		FString Message;
		if (!ParseBrowse(Json, Rows, Text, Message))
		{
			if (BrowseText)
			{
				BrowseText->SetText(FText::FromString(FString::Printf(TEXT("Listings unavailable: %s"), *Message)));
			}
			return;
		}
		BrowseListings = Rows;
		if (BrowseText)
		{
			BrowseText->SetText(FText::FromString(Text));
		}
		return;
	}

	if (Kind == TEXT("mine"))
	{
		TArray<FListing> Rows;
		FString Text;
		FString Message;
		if (!ParseMyListings(Json, Rows, Text, Message))
		{
			if (MyListingsText)
			{
				MyListingsText->SetText(FText::FromString(FString::Printf(TEXT("Your listings unavailable: %s"), *Message)));
			}
			return;
		}
		MyListings = Rows;
		if (MyListingsText)
		{
			MyListingsText->SetText(FText::FromString(Text));
		}
		return;
	}

	// Mutations: list / buy / cancel.
	bMutationInFlight = false;
	FString Message;
	if (!ParseMarketReply(Json, bTransportOk, Message))
	{
		SetStatus(Message);
		return;
	}
	const TSharedPtr<FJsonObject> Root = ParseRootObject(Json);
	const FString ItemId = Root.IsValid() ? StringField(*Root, TEXT("itemId")) : FString();
	const int32 Count = Root.IsValid() ? IntField(*Root, TEXT("count"), 0) : 0;
	const int32 Price = Root.IsValid() ? IntField(*Root, TEXT("price"), 0) : 0;
	if (Kind == TEXT("list"))
	{
		SetStatus(FString::Printf(TEXT("Listed %s x%d for %d credits."), *ItemId, Count, Price));
	}
	else if (Kind == TEXT("buy"))
	{
		const int32 Balance = Root.IsValid() ? IntField(*Root, TEXT("buyerBalance"), -1) : -1;
		SetStatus(Balance >= 0
			? FString::Printf(TEXT("Bought %s x%d for %d credits (balance %d)."), *ItemId, Count, Price, Balance)
			: FString::Printf(TEXT("Bought %s x%d for %d credits."), *ItemId, Count, Price));
	}
	else if (Kind == TEXT("cancel"))
	{
		const int32 Refunded = Root.IsValid() ? IntField(*Root, TEXT("refunded"), Count) : Count;
		SetStatus(FString::Printf(TEXT("Listing cancelled - %d item(s) returned to your pack."), Refunded));
	}
	RefreshAll();
}

void ULFMarketWidget::SetStatus(const FString& Text)
{
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(Text));
	}
}

FString ULFMarketWidget::GetLocalCharacterId() const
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

void ULFMarketWidget::OnRefreshClicked()
{
	SetStatus(TEXT("Refreshing..."));
	RefreshAll();
}

void ULFMarketWidget::OnCloseClicked()
{
	if (ALFPlayerController* PC = Cast<ALFPlayerController>(GetOwningPlayer()))
	{
		PC->CloseMarket();
	}
}

void ULFMarketWidget::OnListClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	FString ItemId = ItemInput ? ItemInput->GetText().ToString().TrimStartAndEnd() : FString();
	const int32 Count = ParseIntInRange(CountInput ? CountInput->GetText().ToString() : FString(), 1, 1000000);
	const int32 Price = ParseIntInRange(PriceInput ? PriceInput->GetText().ToString() : FString(), 1, 1000000000);
	if (ItemId.IsEmpty())
	{
		SetStatus(TEXT("Enter an item id: FerriteShard or Medkit."));
		return;
	}
	if (Count < 1)
	{
		SetStatus(TEXT("Count must be a whole number from 1 to 1000000."));
		return;
	}
	if (Price < 1)
	{
		SetStatus(TEXT("Price must be a whole number from 1 to 1000000000."));
		return;
	}
	// No local character-id check: the client copy of the persistence component never knows this
	// character's backend id (the server owns the Nakama session), so it is empty on remote
	// clients. ServerBackendRpc overwrites characterId with the server-side value before the
	// backend call, and answers not_ready while the character is still loading.
	const FString CharacterId = GetLocalCharacterId();
	const FString ListingId = MakeListingId(FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(12));
	bMutationInFlight = true;
	SetStatus(FString::Printf(TEXT("Listing %s x%d for %d credits..."), *ItemId, Count, Price));
	SendMarketRpc(TEXT("lf_market_list"), BuildListPayload(ListingId, CharacterId, ItemId, Count, Price), TEXT("list"));
}

void ULFMarketWidget::OnBuyClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	const int32 Index = ParseIntInRange(BuyIndexInput ? BuyIndexInput->GetText().ToString() : FString(), 1, 999);
	if (Index < 1 || !BrowseListings.IsValidIndex(Index - 1))
	{
		SetStatus(TEXT("Enter a listing number from the BUY list (press Refresh if it is empty)."));
		return;
	}
	const FListing& Listing = BrowseListings[Index - 1];
	// buyerCharacterId may be empty on a remote client; the server overwrites it.
	const FString CharacterId = GetLocalCharacterId();
	bMutationInFlight = true;
	SetStatus(FString::Printf(TEXT("Buying %s x%d for %d credits..."), *Listing.ItemId, Listing.Count, Listing.Price));
	SendMarketRpc(TEXT("lf_market_buy"), BuildBuyPayload(Listing.ListingId, Listing.SellerUserId, CharacterId), TEXT("buy"));
}

void ULFMarketWidget::OnCancelClicked()
{
	if (bMutationInFlight)
	{
		return;
	}
	const int32 Index = ParseIntInRange(CancelIndexInput ? CancelIndexInput->GetText().ToString() : FString(), 1, 999);
	if (Index < 1 || !MyListings.IsValidIndex(Index - 1))
	{
		SetStatus(TEXT("Enter the number of one of your listings from the MY LISTINGS list."));
		return;
	}
	const FListing& Listing = MyListings[Index - 1];
	if (Listing.Status != TEXT("open"))
	{
		SetStatus(FString::Printf(TEXT("Listing %d is %s and cannot be cancelled."), Index, *Listing.Status));
		return;
	}
	bMutationInFlight = true;
	SetStatus(FString::Printf(TEXT("Cancelling listing %d..."), Index));
	SendMarketRpc(TEXT("lf_market_cancel"), BuildCancelPayload(Listing.ListingId, Listing.SellerUserId), TEXT("cancel"));
}

// ---------------------------------------------------------------------------------------------
// Pure helpers (also exercised by the LivingFrontier.Social.MarketWidgetHelpers automation test)
// ---------------------------------------------------------------------------------------------

FString ULFMarketWidget::MakeListingId(const FString& GuidDigits)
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
	return FString::Printf(TEXT("lst_%s"), *Hex);
}

int32 ULFMarketWidget::ParseIntInRange(const FString& Raw, int32 Min, int32 Max)
{
	const FString Trimmed = Raw.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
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
	// Parse manually: FString::Atoi would silently accept signs/spaces and overflow.
	int64 Value = 0;
	for (const TCHAR Ch : Trimmed)
	{
		Value = Value * 10 + (Ch - TEXT('0'));
		if (Value > Max)
		{
			return -1;
		}
	}
	return Value >= Min ? static_cast<int32>(Value) : -1;
}

bool ULFMarketWidget::ParseBrowse(const FString& Json, TArray<FListing>& OutListings, FString& OutText, FString& OutMessage)
{
	OutListings.Reset();
	OutText.Reset();
	const TSharedPtr<FJsonObject> Root = ParseRootObject(Json);
	if (!Root.IsValid())
	{
		OutMessage = TEXT("bad reply");
		return false;
	}
	if (!BoolField(*Root, TEXT("ok"), false))
	{
		OutMessage = StringField(*Root, TEXT("error"));
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Listings = nullptr;
	if (!Root->TryGetArrayField(TEXT("listings"), Listings) || !Listings || Listings->Num() == 0)
	{
		OutText = TEXT("No open listings. Be the first to sell something.");
		return true;
	}
	TArray<FString> Lines;
	for (const TSharedPtr<FJsonValue>& Value : *Listings)
	{
		const TSharedPtr<FJsonObject>* Object = nullptr;
		if (!Value.IsValid() || !Value->TryGetObject(Object) || !Object || !Object->IsValid())
		{
			continue;
		}
		FListing Listing;
		if (!ListingFromJson(**Object, Listing))
		{
			continue;
		}
		OutListings.Add(Listing);
		Lines.Add(FString::Printf(TEXT("%d. %s x%d - %d credits  (seller %s)"),
			OutListings.Num(), *Listing.ItemId, Listing.Count, Listing.Price, *Listing.SellerUserId));
	}
	OutText = Lines.Num() > 0 ? FString::Join(Lines, TEXT("\n")) : FString(TEXT("No open listings. Be the first to sell something."));
	return true;
}

bool ULFMarketWidget::ParseMyListings(const FString& Json, TArray<FListing>& OutListings, FString& OutText, FString& OutMessage)
{
	OutListings.Reset();
	OutText.Reset();
	const TSharedPtr<FJsonObject> Root = ParseRootObject(Json);
	if (!Root.IsValid())
	{
		OutMessage = TEXT("bad reply");
		return false;
	}
	if (!BoolField(*Root, TEXT("ok"), false))
	{
		OutMessage = StringField(*Root, TEXT("error"));
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Listings = nullptr;
	if (!Root->TryGetArrayField(TEXT("listings"), Listings) || !Listings || Listings->Num() == 0)
	{
		OutText = TEXT("You have no listings yet.");
		return true;
	}
	TArray<FString> Lines;
	for (const TSharedPtr<FJsonValue>& Value : *Listings)
	{
		const TSharedPtr<FJsonObject>* Object = nullptr;
		if (!Value.IsValid() || !Value->TryGetObject(Object) || !Object || !Object->IsValid())
		{
			continue;
		}
		FListing Listing;
		if (!ListingFromJson(**Object, Listing))
		{
			continue;
		}
		OutListings.Add(Listing);
		const FString Status = Listing.Status.IsEmpty() ? FString(TEXT("unknown")) : Listing.Status;
		Lines.Add(FString::Printf(TEXT("%d. [%s] %s x%d - %d credits"),
			OutListings.Num(), *Status, *Listing.ItemId, Listing.Count, Listing.Price));
	}
	OutText = Lines.Num() > 0 ? FString::Join(Lines, TEXT("\n")) : FString(TEXT("You have no listings yet."));
	return true;
}

bool ULFMarketWidget::ParseMarketReply(const FString& Json, bool bTransportOk, FString& OutMessage)
{
	if (!bTransportOk)
	{
		OutMessage = TEXT("Could not reach the backend.");
		return false;
	}
	const TSharedPtr<FJsonObject> Root = ParseRootObject(Json);
	if (!Root.IsValid())
	{
		OutMessage = TEXT("The backend returned an unreadable reply.");
		return false;
	}
	if (BoolField(*Root, TEXT("ok"), false))
	{
		OutMessage.Reset();
		return true;
	}
	const FString Error = StringField(*Root, TEXT("error"));
	const FString Message = StringField(*Root, TEXT("message"));
	OutMessage = Error.IsEmpty()
		? (Message.IsEmpty() ? FString(TEXT("request refused")) : Message)
		: (Message.IsEmpty() ? Error : Error + TEXT(": ") + Message);
	return false;
}

FString ULFMarketWidget::BuildListPayload(const FString& ListingId, const FString& CharacterId, const FString& ItemId, int32 Count, int32 Price)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("listingId"), ListingId);
	Payload->SetStringField(TEXT("characterId"), CharacterId);
	Payload->SetStringField(TEXT("itemId"), ItemId);
	Payload->SetNumberField(TEXT("count"), Count);
	Payload->SetNumberField(TEXT("price"), Price);
	return SerializeJsonObject(Payload);
}

FString ULFMarketWidget::BuildBuyPayload(const FString& ListingId, const FString& SellerUserId, const FString& BuyerCharacterId)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("listingId"), ListingId);
	Payload->SetStringField(TEXT("sellerUserId"), SellerUserId);
	Payload->SetStringField(TEXT("buyerCharacterId"), BuyerCharacterId);
	return SerializeJsonObject(Payload);
}

FString ULFMarketWidget::BuildCancelPayload(const FString& ListingId, const FString& SellerUserId)
{
	TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
	Payload->SetStringField(TEXT("listingId"), ListingId);
	Payload->SetStringField(TEXT("sellerUserId"), SellerUserId);
	return SerializeJsonObject(Payload);
}

int32 ULFMarketWidget::ParseWalletCount(const FString& WalletText, const FString& Label)
{
	// Wallet line: "You: Credits 12   |   Ferrite Shard 2   |   Field Medkit 0   (...)".
	const FString Needle = Label + TEXT(" ");
	int32 Pos = WalletText.Find(Needle, ESearchCase::CaseSensitive);
	if (Pos == INDEX_NONE)
	{
		return -1;
	}
	Pos += Needle.Len();
	int32 Value = 0;
	bool bAny = false;
	while (Pos < WalletText.Len() && WalletText[Pos] >= TEXT('0') && WalletText[Pos] <= TEXT('9'))
	{
		Value = Value * 10 + (WalletText[Pos] - TEXT('0'));
		bAny = true;
		++Pos;
	}
	return bAny ? Value : -1;
}

void ULFMarketWidget::ProbeRunAction(const FString& Action, const FString& Arg1, const FString& Arg2, const FString& Arg3)
{
	if (Action == TEXT("list"))
	{
		if (ItemInput) { ItemInput->SetText(FText::FromString(Arg1)); }
		if (CountInput) { CountInput->SetText(FText::FromString(Arg2)); }
		if (PriceInput) { PriceInput->SetText(FText::FromString(Arg3)); }
		OnListClicked();
	}
	else if (Action == TEXT("buy"))
	{
		if (BuyIndexInput) { BuyIndexInput->SetText(FText::FromString(Arg1)); }
		OnBuyClicked();
	}
	else if (Action == TEXT("cancel"))
	{
		if (CancelIndexInput) { CancelIndexInput->SetText(FText::FromString(Arg1)); }
		OnCancelClicked();
	}
	else if (Action == TEXT("refresh"))
	{
		OnRefreshClicked();
	}
}

FString ULFMarketWidget::ProbeGetStatus() const
{
	return StatusText ? StatusText->GetText().ToString() : FString();
}

FString ULFMarketWidget::ProbeGetBrowseText() const
{
	return BrowseText ? BrowseText->GetText().ToString() : FString();
}

FString ULFMarketWidget::ProbeGetMyListingsText() const
{
	return MyListingsText ? MyListingsText->GetText().ToString() : FString();
}

FString ULFMarketWidget::ProbeGetWalletText() const
{
	return WalletText ? WalletText->GetText().ToString() : FString();
}

void ULFMarketWidget::ProbePumpReplies()
{
	DispatchReplies();
	UpdateWallet();
}
