#include "LFPlayerController.h"

#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "LFAccountSubsystem.h"
#include "Dom/JsonObject.h"
#include "LFChatWidget.h"
#include "LFCharacterSheetWidget.h"
#include "LFCraftingWidget.h"
#include "LFGameHUDWidget.h"
#include "LFInventoryWidget.h"
#include "LFGameplay.h"
#include "LFGuildWidget.h"
#include "LFLandingHUD.h"
#include "LFMapWidget.h"
#include "LFMarketWidget.h"
#include "LFMainMenuWidget.h"
#include "LFMissionWidget.h"
#include "LFPersistenceComponent.h"
#include "LFSettingsWidget.h"
#include "LFSettlementWidget.h"
#include "LFSocialWidget.h"
#include "LFTradeWidget.h"
#include "LivingFrontierCharacter.h"
#include "Misc/CommandLine.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ALFPlayerController::ALFPlayerController()
{
	bShowMouseCursor = false;
}

void ALFPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	// UI tick (T-163): original synthesized S_UI, played when a panel opens or closes.
	UiClickSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_UI.S_UI"));

	FString AccountTestCredentials;
	if (FParse::Value(FCommandLine::Get(), TEXT("lfaccounttest="), AccountTestCredentials) && !AccountTestCredentials.IsEmpty())
	{
		// Headless end-to-end account check: bypass the menu and drive the real sign-in / pilot
		// selection / session handoff / persistence path with a throwaway account.
		RunAccountSelfTest(AccountTestCredentials);
		return;
	}

	// Hand the signed-in account session (if any) to the server copy of this controller. The
	// menu is opened below for real standalone sessions; the account itself was signed in before
	// the level travel and lives on the GameInstance subsystem.
	TryProvideAccountSession();

	// Automated runs drive the world directly (the harness never clicks a menu); show the front-end
	// overlay only for real sessions.
	if (FParse::Param(FCommandLine::Get(), TEXT("lfautotest"))
		|| FParse::Param(FCommandLine::Get(), TEXT("lfvisualqa")))
	{
		return;
	}
	// Only a standalone launch is the front door. After the menu's Host button the level is
	// reloaded with ?listen (NM_ListenServer) and after Join this world is NM_Client; showing
	// the menu again there would block the player (and Host again would loop).
	if (UWorld* World = GetWorld())
	{
		if (World->GetNetMode() != NM_Standalone)
		{
			return;
		}
	}
	OpenMainMenu();
}

void ALFPlayerController::PlayUiSound()
{
	if (!IsLocalController())
	{
		return;
	}
	if (!UiClickSound)
	{
		UiClickSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_UI.S_UI"));
	}
	const float Volume = FLFClientSettings::GetSfxVolume();
	if (UiClickSound && Volume > 0.f)
	{
		UGameplayStatics::PlaySound2D(this, UiClickSound, Volume * 0.6f);
	}
}

void ALFPlayerController::AccountSelfTestReport(const FString& Stage, bool bPass)
{
	if (bPass)
	{
		UE_LOG(LogLFGameplay, Log, TEXT("LF AccountTest: PASS %s"), *Stage);
	}
	else
	{
		UE_LOG(LogLFGameplay, Error, TEXT("LF AccountTest: FAIL %s"), *Stage);
	}
}

void ALFPlayerController::RunAccountSelfTest(const FString& Credentials)
{
	bAccountSelfTest = true;
	AccountSelfTestStage = 1;
	FString Email = Credentials;
	FString Password;
	Credentials.Split(TEXT(":"), &Email, &Password);
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account || Email.IsEmpty() || Password.IsEmpty())
	{
		AccountSelfTestReport(TEXT("account subsystem / credentials"), false);
		return;
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LF AccountTest: signing in as '%s' (stage 1)."), *Email);
	TWeakObjectPtr<ALFPlayerController> WeakThis(this);
	Account->SignIn(Email, Password, [WeakThis](bool bOk, const FString& Error)
	{
		ALFPlayerController* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->AccountSelfTestReport(FString::Printf(TEXT("sign-in (%s)"), *Error), bOk);
		if (!bOk)
		{
			return;
		}
		ULFAccountSubsystem* SignedIn = ULFAccountSubsystem::Get(Self);
		if (!SignedIn)
		{
			return;
		}
		SignedIn->RefreshCharacters([WeakThis](bool bListOk, const FString& ListError)
		{
			ALFPlayerController* Inner = WeakThis.Get();
			if (!Inner)
			{
				return;
			}
			Inner->AccountSelfTestReport(FString::Printf(TEXT("character list (%s)"), *ListError), bListOk);
			ULFAccountSubsystem* Current = ULFAccountSubsystem::Get(Inner);
			if (!bListOk || !Current)
			{
				return;
			}
			UE_LOG(LogLFGameplay, Log, TEXT("LF AccountTest: account %s has %d character(s)."), *Current->GetUserId(), Current->GetCharacters().Num());
			if (Current->GetCharacters().Num() == 0)
			{
				Current->CreateCharacter(TEXT("Pathfinder"), [WeakThis](bool bCreated, const FString& CreateError)
				{
					ALFPlayerController* Third = WeakThis.Get();
					if (!Third)
					{
						return;
					}
					Third->AccountSelfTestReport(FString::Printf(TEXT("create character (%s)"), *CreateError), bCreated);
					if (bCreated)
					{
						Third->FinishAccountSelfTest();
					}
				});
				return;
			}
			if (!Current->HasSelectedCharacter())
			{
				Current->SelectCharacter(Current->GetCharacters()[0].CharacterId, Current->GetCharacters()[0].Name);
			}
			Inner->FinishAccountSelfTest();
		});
	});
}

void ALFPlayerController::FinishAccountSelfTest()
{
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account || !Account->HasSelectedCharacter())
	{
		AccountSelfTestReport(TEXT("a pilot is selected"), false);
		return;
	}
	AccountSelfTestExpectedCharacterId = Account->GetSelectedCharacterId();
	UE_LOG(LogLFGameplay, Log, TEXT("LF AccountTest: selected pilot %s ('%s'), user %s. Handing session to the server ..."),
		*Account->GetSelectedCharacterId(), *Account->GetSelectedCharacterName(), *Account->GetUserId());
	AccountSessionSendAttempts = 0;
	TryProvideAccountSession();
	if (GetWorld())
	{
		GetWorldTimerManager().SetTimer(AccountSessionSendTimer, this, &ALFPlayerController::AccountSelfTestSaveNow, 6.f, false);
	}
}

void ALFPlayerController::AccountSelfTestSaveNow()
{
	ALivingFrontierCharacter* OwnedCharacter = Cast<ALivingFrontierCharacter>(GetPawn());
	ULFPersistenceComponent* Persistence = OwnedCharacter ? OwnedCharacter->GetPersistence() : nullptr;
	if (!Persistence)
	{
		AccountSelfTestReport(TEXT("pawn persistence component exists"), false);
		return;
	}
	const bool bReady = Persistence->GetState() == ELFPersistenceState::Ready;
	const FString CharId = Persistence->GetCharacterId();
	const bool bCorrectCharacter = CharId == AccountSelfTestExpectedCharacterId;
	AccountSelfTestReport(FString::Printf(TEXT("persistence ready (%s), status '%s', character '%s' expected '%s'"),
		*CharId, *Persistence->GetStatusText(), *CharId, *AccountSelfTestExpectedCharacterId),
		bReady && bCorrectCharacter);
	if (bReady && bCorrectCharacter)
	{
		AccountSelfTestStage = 2;
		Persistence->SaveNow();
		if (GetWorld())
		{
			GetWorldTimerManager().SetTimer(AccountSessionSendTimer, this, &ALFPlayerController::AccountSelfTestReportFinal, 4.f, false);
		}
	}
	else
	{
		AccountSelfTestStage = 99;
		if (GetWorld())
		{
			GetWorldTimerManager().SetTimer(AccountSessionSendTimer, this, &ALFPlayerController::AccountSelfTestQuit, 1.f, false);
		}
	}
}

void ALFPlayerController::AccountSelfTestReportFinal()
{
	ALivingFrontierCharacter* OwnedCharacter = Cast<ALivingFrontierCharacter>(GetPawn());
	ULFPersistenceComponent* Persistence = OwnedCharacter ? OwnedCharacter->GetPersistence() : nullptr;
	if (!Persistence)
	{
		AccountSelfTestReport(TEXT("final persistence report"), false);
		AccountSelfTestQuit();
		return;
	}
	const int32 Stored = Persistence->GetLastStoredSequence();
	const bool bPass = Persistence->GetState() == ELFPersistenceState::Ready && Stored >= 2;
	AccountSelfTestReport(FString::Printf(TEXT("account save landed - stored seq %d, status '%s', character '%s'"),
		Stored, *Persistence->GetStatusText(), *Persistence->GetCharacterId()), bPass);
	AccountSelfTestStage = bPass ? 3 : 99;
	AccountSelfTestQuit();
}

void ALFPlayerController::AccountSelfTestQuit()
{
	UE_LOG(LogLFGameplay, Log, TEXT("LF AccountTest: RESULT %s (character %s)."),
		AccountSelfTestStage == 3 ? TEXT("PASS") : TEXT("FAIL"), *AccountSelfTestExpectedCharacterId);
	UE_LOG(LogLFGameplay, Log, TEXT("LF AccountTest: requesting exit after the account test."));
	FPlatformMisc::RequestExit(false);
}

void ALFPlayerController::TryProvideAccountSession()
{
	ULFAccountSubsystem* Account = ULFAccountSubsystem::Get(this);
	if (!Account || !Account->IsSignedIn() || !Account->HasSelectedCharacter())
	{
		return; // dev bridge / guest path - nothing to send
	}

	++AccountSessionSendAttempts;
	const FString& Token = Account->GetAuthToken();
	if (HasAuthority())
	{
		ServerProvideAccountSession_Implementation(Token, Account->GetUserId(), Account->GetEmail(),
			Account->GetSelectedCharacterId(), Account->GetSelectedCharacterName());
		return;
	}

	ServerProvideAccountSession(Token, Account->GetUserId(), Account->GetEmail(),
		Account->GetSelectedCharacterId(), Account->GetSelectedCharacterName());

	// The first message can race the server finishing connection setup; a couple of cheap
	// repeats (idempotent server-side) make the handoff reliable without blocking the menu.
	if (AccountSessionSendAttempts < 4 && GetWorld())
	{
		GetWorldTimerManager().SetTimer(AccountSessionSendTimer, this,
			&ALFPlayerController::TryProvideAccountSession, 1.0f, false);
	}
}

void ALFPlayerController::RefreshAccountSession()
{
	if (IsLocalController())
	{
		AccountSessionSendAttempts = 0;
		TryProvideAccountSession();
	}
}

void ALFPlayerController::ClearAccountSession()
{
	if (!HasAuthority())
	{
		return;
	}
	bHasAccountSession = false;
	AccountSessionToken.Reset();
	AccountUserId.Reset();
	AccountEmail.Reset();
	SelectedAccountCharacterId.Reset();
	SelectedAccountCharacterName.Reset();
	if (ALivingFrontierCharacter* OwnedCharacter = Cast<ALivingFrontierCharacter>(GetPawn()))
	{
		if (ULFPersistenceComponent* Persistence = OwnedCharacter->GetPersistence())
		{
			Persistence->OnAccountSessionCleared();
		}
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LF Account: cleared the account session on the game server; reverting to the guest character."));
}

bool ALFPlayerController::ServerProvideAccountSession_Validate(const FString& InToken, const FString& InUserId,
	const FString& InEmail, const FString& InCharacterId, const FString& InCharacterName)
{
	if (InToken.IsEmpty() || InToken.Len() > 8192 || InUserId.Len() > 64 || InEmail.Len() > 160)
	{
		return false;
	}
	if (InCharacterId.IsEmpty() || InCharacterId.Len() > 40)
	{
		return false;
	}
	for (const TCHAR Ch : InCharacterId)
	{
		if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
		{
			return false;
		}
	}
	return InCharacterName.Len() <= 64;
}

void ALFPlayerController::ServerProvideAccountSession_Implementation(const FString& InToken, const FString& InUserId,
	const FString& InEmail, const FString& InCharacterId, const FString& InCharacterName)
{
	AccountSessionToken = InToken;
	AccountUserId = InUserId;
	AccountEmail = InEmail;
	SelectedAccountCharacterId = InCharacterId;
	SelectedAccountCharacterName = InCharacterName;
	bHasAccountSession = true;

	UE_LOG(LogLFGameplay, Log, TEXT("LF Account: session received on the game server for user %s, character %s ('%s')."),
		*AccountUserId, *SelectedAccountCharacterId, *SelectedAccountCharacterName);

	// If the pawn already exists, its persistence component can switch from "waiting for the
	// account session" to joining it now. If the pawn is not spawned yet it will read the
	// session from this controller when it begins play.
	if (ALivingFrontierCharacter* OwnedCharacter = Cast<ALivingFrontierCharacter>(GetPawn()))
	{
		if (ULFPersistenceComponent* Persistence = OwnedCharacter->GetPersistence())
		{
			Persistence->OnAccountSessionAvailable();
		}
	}
}

void ALFPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindAction(TEXT("Trade"), IE_Pressed, this, &ALFPlayerController::ToggleTrade);
		InputComponent->BindAction(TEXT("Guild"), IE_Pressed, this, &ALFPlayerController::ToggleGuild);
		InputComponent->BindAction(TEXT("Market"), IE_Pressed, this, &ALFPlayerController::ToggleMarket);
		InputComponent->BindAction(TEXT("Chat"), IE_Pressed, this, &ALFPlayerController::ToggleChat);
		InputComponent->BindAction(TEXT("ChatEscape"), IE_Pressed, this, &ALFPlayerController::HandleEscape);
		BindPanelShortcutKeys();
		// F1: the HUD controls overlay. A fixed engine key (not rebindable, not stored in the
		// panel-shortcut table), so a player who has rebound every panel key can still find
		// the key reference from the one-line hint the HUD always shows.
		InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ALFPlayerController::ToggleHudHelp);
	}
}

void ALFPlayerController::BindPanelShortcutKeys()
{
	if (!InputComponent)
	{
		return;
	}
	// The panel shortcuts have no Input.ini mapping; they are bound directly from the local
	// [LFControls] settings (defaults I/M/C/O/K/N/L) so they work in a cooked run and can be
	// rebound in the settings panel (T-139).
	auto BindPanelKey = [this](ELFPanelShortcut Shortcut, void (ALFPlayerController::*Handler)())
	{
		const FKey Key = FLFClientSettings::GetPanelKey(Shortcut);
		InputComponent->BindKey(Key, IE_Pressed, this, Handler);
		BoundPanelKeys.Add(Key);
	};
	BindPanelKey(ELFPanelShortcut::Inventory, &ALFPlayerController::ToggleInventory);
	BindPanelKey(ELFPanelShortcut::Map, &ALFPlayerController::ToggleMap);
	BindPanelKey(ELFPanelShortcut::Crafting, &ALFPlayerController::ToggleCrafting);
	BindPanelKey(ELFPanelShortcut::Social, &ALFPlayerController::ToggleSocial);
	BindPanelKey(ELFPanelShortcut::CharacterSheet, &ALFPlayerController::ToggleCharacterSheet);
	BindPanelKey(ELFPanelShortcut::Settlement, &ALFPlayerController::ToggleSettlement);
	BindPanelKey(ELFPanelShortcut::Mission, &ALFPlayerController::ToggleMission);
}

void ALFPlayerController::RebindPanelShortcutKeys()
{
	if (!InputComponent)
	{
		return;
	}
	// KeyBindings is the public key-binding array of UInputComponent; remove only the panel key
	// bindings added last time (IE_Pressed on a recorded key), leaving the action bindings alone.
	for (const FKey& OldKey : BoundPanelKeys)
	{
		InputComponent->KeyBindings.RemoveAll([&OldKey](const FInputKeyBinding& Binding)
		{
			return Binding.KeyEvent == IE_Pressed && Binding.Chord.Key == OldKey;
		});
	}
	BoundPanelKeys.Reset();
	BindPanelShortcutKeys();
}

void ALFPlayerController::ToggleTrade()
{
	if (!IsLocalController())
	{
		return;
	}

	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
		return;
	}
	OpenTrade();
}

void ALFPlayerController::OpenTrade()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!TradeWidget)
	{
		TradeWidget = CreateWidget<ULFTradeWidget>(this, ULFTradeWidget::StaticClass());
		if (TradeWidget)
		{
			TradeWidget->AddToViewport(20);
		}
	}
	if (!TradeWidget)
	{
		return;
	}

	TradeWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	// GameAndUI, not UIOnly: the world keeps ticking and the player can still see it behind the
	// panel; the cursor is shown so the buttons and text fields are usable.
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(TradeWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseTrade()
{
	PlayUiSound();
	if (TradeWidget)
	{
		TradeWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

void ALFPlayerController::ToggleGuild()
{
	if (!IsLocalController())
	{
		return;
	}

	if (GuildWidget && GuildWidget->IsPanelOpen())
	{
		CloseGuild();
		return;
	}
	OpenGuild();
}

void ALFPlayerController::OpenGuild()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!GuildWidget)
	{
		GuildWidget = CreateWidget<ULFGuildWidget>(this, ULFGuildWidget::StaticClass());
		if (GuildWidget)
		{
			GuildWidget->AddToViewport(20);
		}
	}
	if (!GuildWidget)
	{
		return;
	}

	GuildWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	// GameAndUI, not UIOnly: the world keeps ticking behind the panel and the cursor is shown so
	// the text fields and buttons are usable.
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(GuildWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseGuild()
{
	PlayUiSound();
	if (GuildWidget)
	{
		GuildWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsGuildPanelOpen() const
{
	return GuildWidget && GuildWidget->IsPanelOpen();
}

ULFGuildWidget* ALFPlayerController::GetGuildWidget() const
{
	return GuildWidget;
}

ULFMarketWidget* ALFPlayerController::GetMarketWidget() const
{
	return MarketWidget;
}

bool ALFPlayerController::ServerBackendRpc_Validate(int32 InRequestId, const FString& InRpcId, const FString& InJsonPayload)
{
	// Frontier Guilds (lf_guild_*) and Frontier Exchange (lf_market_*) only. The backend validates
	// every field; the allowlist keeps this RPC from proxying anything else.
	static const TCHAR* const AllowedRpcs[] = {
		TEXT("lf_guild_list"), TEXT("lf_guild_my"), TEXT("lf_guild_info"),
		TEXT("lf_guild_create"), TEXT("lf_guild_join"), TEXT("lf_guild_leave"), TEXT("lf_guild_kick"),
		TEXT("lf_market_list"), TEXT("lf_market_browse"), TEXT("lf_market_buy"),
		TEXT("lf_market_cancel"), TEXT("lf_market_my_listings")
	};
	bool bAllowed = false;
	for (const TCHAR* Id : AllowedRpcs)
	{
		if (InRpcId == Id)
		{
			bAllowed = true;
			break;
		}
	}
	const bool bOk = bAllowed && InJsonPayload.Len() <= 512;
	if (!bOk)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF BackendRpc: validation refused %s (%d chars)"), *InRpcId, InJsonPayload.Len());
	}
	return bOk;
}

namespace
{
	/** True when a backend reply JSON has "ok": true. */
	bool LfBackendReplyOk(const FString& Json)
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
		{
			return false;
		}
		bool bOk = false;
		Root->TryGetBoolField(TEXT("ok"), bOk);
		return bOk;
	}

	/** A local refusal reply in the same shape the backend uses. */
	FString LfBackendErrorReply(const TCHAR* Error, const TCHAR* Message)
	{
		TSharedPtr<FJsonObject> Payload = MakeShared<FJsonObject>();
		Payload->SetBoolField(TEXT("ok"), false);
		Payload->SetStringField(TEXT("error"), Error);
		Payload->SetStringField(TEXT("message"), Message);
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
		return Out;
	}
}

void ALFPlayerController::ServerBackendRpc_Implementation(int32 InRequestId, const FString& InRpcId, const FString& InJsonPayload)
{
	// NOTE: local name cannot be 'Character' - APlayerController already has a member with that name.
	ALivingFrontierCharacter* PawnCharacter = Cast<ALivingFrontierCharacter>(GetPawn());
	ULFPersistenceComponent* Persistence = PawnCharacter ? PawnCharacter->GetPersistence() : nullptr;
	UE_LOG(LogLFGameplay, Log, TEXT("LF BackendRpc: request %d %s for pawn %s (persistence %s)"),
		InRequestId, *InRpcId, *GetNameSafe(PawnCharacter), Persistence ? TEXT("present") : TEXT("MISSING"));
	if (!Persistence)
	{
		ClientBackendReply(InRequestId, false, FString());
		return;
	}

	// The server is the authority on who is acting: the client's payload may carry these
	// identity fields, but they are overwritten with this account's own character / user id
	// before the backend call, so a forged payload cannot spend another character's items.
	const FString MyCharacterId = Persistence->GetCharacterId();
	const FString MyUserId = Persistence->GetAccountUserId();
	const bool bGuildCreate = InRpcId == TEXT("lf_guild_create");
	const bool bGuildJoin = InRpcId == TEXT("lf_guild_join");
	const bool bMarketList = InRpcId == TEXT("lf_market_list");
	const bool bMarketBuy = InRpcId == TEXT("lf_market_buy");
	const bool bMarketCancel = InRpcId == TEXT("lf_market_cancel");
	const bool bNeedsCharacter = bGuildCreate || bGuildJoin || bMarketList || bMarketBuy;

	FString Patched = InJsonPayload.IsEmpty() ? FString(TEXT("{}")) : InJsonPayload;
	if (bNeedsCharacter || bMarketCancel)
	{
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Patched);
		TSharedPtr<FJsonObject> Object;
		if (!FJsonSerializer::Deserialize(Reader, Object) || !Object.IsValid())
		{
			ClientBackendReply(InRequestId, true, LfBackendErrorReply(TEXT("invalid_payload"), TEXT("payload must be a JSON object")));
			return;
		}
		if (bNeedsCharacter)
		{
			if (MyCharacterId.IsEmpty())
			{
				ClientBackendReply(InRequestId, true, LfBackendErrorReply(TEXT("not_ready"), TEXT("your character is not loaded on the server yet")));
				return;
			}
			Object->SetStringField(bMarketBuy ? TEXT("buyerCharacterId") : TEXT("characterId"), MyCharacterId);
		}
		if (bMarketCancel)
		{
			if (MyUserId.IsEmpty())
			{
				ClientBackendReply(InRequestId, true, LfBackendErrorReply(TEXT("not_ready"), TEXT("your account is not connected on the server yet")));
				return;
			}
			Object->SetStringField(TEXT("sellerUserId"), MyUserId);
		}
		FString Out;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Object.ToSharedRef(), Writer);
		Patched = Out;
	}

	// The server's persistence component is where this player's authenticated Nakama session
	// lives (the client copy is disabled by design), so the backend call is made here.
	const bool bMarketMutation = bMarketList || bMarketBuy || bMarketCancel;
	TWeakObjectPtr<ULFPersistenceComponent> WeakPersistence(Persistence);
	Persistence->CallBackendRpc(InRpcId, Patched,
		[WeakThis = TWeakObjectPtr<ALFPlayerController>(this), InRequestId, bMarketMutation, WeakPersistence](bool bTransportOk, const FString& Reply)
		{
			ALFPlayerController* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			if (bMarketMutation && bTransportOk && LfBackendReplyOk(Reply))
			{
				// The backend has already moved credits/items (escrow on list, payment on buy,
				// refund on cancel). Re-read the stored character so the next debounced save
				// cannot overwrite the settled state - the same guard the trade flow uses.
				if (ULFPersistenceComponent* LivePersistence = WeakPersistence.Get())
				{
					LivePersistence->ReloadAfterTrade();
				}
			}
			Self->ClientBackendReply(InRequestId, bTransportOk, Reply);
		});
}

void ALFPlayerController::ClientBackendReply_Implementation(int32 InRequestId, bool bTransportOk, const FString& InJsonPayload)
{
	UE_LOG(LogLFGameplay, Log, TEXT("LF BackendRpc: reply %d transport=%s (%d chars)"), InRequestId, bTransportOk ? TEXT("ok") : TEXT("failed"), InJsonPayload.Len());
	FLFBackendReply Reply;
	Reply.RequestId = InRequestId;
	Reply.bTransportOk = bTransportOk;
	Reply.Json = InJsonPayload;
	BackendReplyInbox.Add(Reply);
	if (BackendReplyInbox.Num() > 16)
	{
		BackendReplyInbox.RemoveAt(0, BackendReplyInbox.Num() - 16);
	}
}

bool ALFPlayerController::ConsumeBackendReply(int32& OutRequestId, bool& bOutTransportOk, FString& OutJson)
{
	if (BackendReplyInbox.Num() == 0)
	{
		return false;
	}
	const FLFBackendReply Reply = BackendReplyInbox[0];
	BackendReplyInbox.RemoveAt(0);
	OutRequestId = Reply.RequestId;
	bOutTransportOk = Reply.bTransportOk;
	OutJson = Reply.Json;
	return true;
}

void ALFPlayerController::ToggleMarket()
{
	if (!IsLocalController())
	{
		return;
	}
	if (MarketWidget && MarketWidget->IsPanelOpen())
	{
		CloseMarket();
		return;
	}
	OpenMarket();
}

void ALFPlayerController::OpenMarket()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!MarketWidget)
	{
		MarketWidget = CreateWidget<ULFMarketWidget>(this, ULFMarketWidget::StaticClass());
		if (MarketWidget)
		{
			MarketWidget->AddToViewport(20);
		}
	}
	if (!MarketWidget)
	{
		return;
	}

	MarketWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(MarketWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseMarket()
{
	PlayUiSound();
	if (MarketWidget)
	{
		MarketWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsMarketPanelOpen() const
{
	return MarketWidget && MarketWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleChat()
{
	if (!IsLocalController())
	{
		return;
	}

	// Chat and trade both need the cursor and keyboard focus, so opening one closes the other
	// rather than leaving two panels competing for the same input mode.
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
		return;
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
	}
	OpenChat();
}

void ALFPlayerController::OpenChat()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	ChatWidget = EnsureChatWidget();
	if (!ChatWidget)
	{
		return;
	}

	ChatWidget->OpenChat();
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(ChatWidget->TakeWidget());
	SetInputMode(Mode);
}

ULFChatWidget* ALFPlayerController::EnsureChatWidget()
{
	if (!ChatWidget && IsLocalController())
	{
		ChatWidget = CreateWidget<ULFChatWidget>(this, ULFChatWidget::StaticClass());
		if (ChatWidget)
		{
			ChatWidget->AddToViewport(15);
		}
	}
	return ChatWidget;
}

void ALFPlayerController::ClientPrivateMessage_Implementation(const FString& OtherName, const FString& Text, bool bOutgoing)
{
	if (ULFChatWidget* Widget = EnsureChatWidget())
	{
		const bool bAccepted = Widget->ReceivePrivateMessage(OtherName, Text, bOutgoing);
		if (!bOutgoing && bAccepted && !Widget->IsChatOpen())
		{
			if (ALFLandingHUD* Hud = Cast<ALFLandingHUD>(GetHUD()))
			{
				if (ULFGameHUDWidget* HudWidget = Hud->GetHUDWidget())
				{
					HudWidget->ShowPrivateMessageToast(OtherName, Text);
				}
			}
		}
	}
}

void ALFPlayerController::ClientPrivateNotice_Implementation(const FString& Notice)
{
	if (ULFChatWidget* Widget = EnsureChatWidget())
	{
		Widget->ReceivePrivateNotice(Notice);
	}
}

bool ALFPlayerController::HasPrivateLineContaining(const FString& Fragment) const
{
	return ChatWidget && ChatWidget->HasPrivateLineContaining(Fragment);
}

void ALFPlayerController::CloseChat()
{
	PlayUiSound();
	if (ChatWidget)
	{
		ChatWidget->CloseChat();
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

void ALFPlayerController::HandleEscape()
{
	if (!IsLocalController())
	{
		return;
	}

	// Escape first dismisses whatever panel currently has the keyboard, and only opens the
	// settings panel when nothing else is open.
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
		return;
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
		return;
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
		return;
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
		return;
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
		return;
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
		return;
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
		return;
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
		return;
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
		return;
	}
	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
		return;
	}
	if (GuildWidget && GuildWidget->IsPanelOpen())
	{
		CloseGuild();
		return;
	}
	if (MarketWidget && MarketWidget->IsPanelOpen())
	{
		CloseMarket();
		return;
	}
	OpenSettings();
}

void ALFPlayerController::OpenSettings()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!SettingsWidget)
	{
		SettingsWidget = CreateWidget<ULFSettingsWidget>(this, ULFSettingsWidget::StaticClass());
		if (SettingsWidget)
		{
			SettingsWidget->AddToViewport(18);
		}
	}
	if (!SettingsWidget)
	{
		return;
	}

	SettingsWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(SettingsWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseSettings()
{
	PlayUiSound();
	if (SettingsWidget)
	{
		SettingsWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsSettingsPanelOpen() const
{
	return SettingsWidget && SettingsWidget->IsPanelOpen();
}

void ALFPlayerController::ProbeApplyQuality(int32 Level)
{
	if (SettingsWidget)
	{
		SettingsWidget->ApplyQualityForProbe(Level);
	}
}

void ALFPlayerController::OpenMainMenu()
{
	if (!IsLocalController())
	{
		return;
	}

	if (!MainMenuWidget)
	{
		MainMenuWidget = CreateWidget<ULFMainMenuWidget>(this, ULFMainMenuWidget::StaticClass());
		if (MainMenuWidget)
		{
			MainMenuWidget->AddToViewport(30);
		}
	}
	if (!MainMenuWidget)
	{
		return;
	}

	MainMenuWidget->SetMenuOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(MainMenuWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseMainMenu()
{
	if (MainMenuWidget)
	{
		MainMenuWidget->SetMenuOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsMainMenuOpen() const
{
	return MainMenuWidget && MainMenuWidget->IsMenuOpen();
}

void ALFPlayerController::ToggleInventory()
{
	if (!IsLocalController())
	{
		return;
	}

	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
	}
	OpenInventory();
}

void ALFPlayerController::OpenInventory()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!InventoryWidget)
	{
		InventoryWidget = CreateWidget<ULFInventoryWidget>(this, ULFInventoryWidget::StaticClass());
		if (InventoryWidget)
		{
			InventoryWidget->AddToViewport(17);
		}
	}
	if (!InventoryWidget)
	{
		return;
	}

	InventoryWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(InventoryWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseInventory()
{
	PlayUiSound();
	if (InventoryWidget)
	{
		InventoryWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsInventoryPanelOpen() const
{
	return InventoryWidget && InventoryWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleHudHelp()
{
	if (!IsLocalController())
	{
		return;
	}
	if (ALFLandingHUD* Hud = Cast<ALFLandingHUD>(GetHUD()))
	{
		if (ULFGameHUDWidget* HudWidget = Hud->GetHUDWidget())
		{
			HudWidget->ToggleControlsHelp();
		}
	}
}

bool ALFPlayerController::IsHudHelpOpen() const
{
	if (const ALFLandingHUD* Hud = Cast<ALFLandingHUD>(GetHUD()))
	{
		if (const ULFGameHUDWidget* HudWidget = Hud->GetHUDWidget())
		{
			return HudWidget->IsControlsHelpOpen();
		}
	}
	return false;
}

void ALFPlayerController::ToggleMap()
{
	if (!IsLocalController())
	{
		return;
	}

	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
	}
	OpenMap();
}

void ALFPlayerController::OpenMap()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!MapWidget)
	{
		MapWidget = CreateWidget<ULFMapWidget>(this, ULFMapWidget::StaticClass());
		if (MapWidget)
		{
			MapWidget->AddToViewport(16);
		}
	}
	if (!MapWidget)
	{
		return;
	}

	MapWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(MapWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseMap()
{
	PlayUiSound();
	if (MapWidget)
	{
		MapWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsMapPanelOpen() const
{
	return MapWidget && MapWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleCrafting()
{
	if (!IsLocalController())
	{
		return;
	}

	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
	}
	OpenCrafting();
}

void ALFPlayerController::OpenCrafting()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!CraftingWidget)
	{
		CraftingWidget = CreateWidget<ULFCraftingWidget>(this, ULFCraftingWidget::StaticClass());
		if (CraftingWidget)
		{
			CraftingWidget->AddToViewport(19);
		}
	}
	if (!CraftingWidget)
	{
		return;
	}

	CraftingWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(CraftingWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseCrafting()
{
	PlayUiSound();
	if (CraftingWidget)
	{
		CraftingWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsCraftingPanelOpen() const
{
	return CraftingWidget && CraftingWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleSocial()
{
	if (!IsLocalController())
	{
		return;
	}

	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
	}
	OpenSocial();
}

void ALFPlayerController::OpenSocial()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!SocialWidget)
	{
		SocialWidget = CreateWidget<ULFSocialWidget>(this, ULFSocialWidget::StaticClass());
		if (SocialWidget)
		{
			SocialWidget->AddToViewport(21);
		}
	}
	if (!SocialWidget)
	{
		return;
	}

	SocialWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(SocialWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseSocial()
{
	PlayUiSound();
	if (SocialWidget)
	{
		SocialWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsSocialPanelOpen() const
{
	return SocialWidget && SocialWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleCharacterSheet()
{
	if (!IsLocalController())
	{
		return;
	}

	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	OpenCharacterSheet();
}

void ALFPlayerController::OpenCharacterSheet()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!CharacterSheetWidget)
	{
		CharacterSheetWidget = CreateWidget<ULFCharacterSheetWidget>(this, ULFCharacterSheetWidget::StaticClass());
		if (CharacterSheetWidget)
		{
			CharacterSheetWidget->AddToViewport(22);
		}
	}
	if (!CharacterSheetWidget)
	{
		return;
	}

	CharacterSheetWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(CharacterSheetWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseCharacterSheet()
{
	PlayUiSound();
	if (CharacterSheetWidget)
	{
		CharacterSheetWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsCharacterSheetOpen() const
{
	return CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleSettlement()
{
	if (!IsLocalController())
	{
		return;
	}

	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	OpenSettlement();
}

void ALFPlayerController::OpenSettlement()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
	}

	if (!SettlementWidget)
	{
		SettlementWidget = CreateWidget<ULFSettlementWidget>(this, ULFSettlementWidget::StaticClass());
		if (SettlementWidget)
		{
			SettlementWidget->AddToViewport(23);
		}
	}
	if (!SettlementWidget)
	{
		return;
	}

	SettlementWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(SettlementWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseSettlement()
{
	PlayUiSound();
	if (SettlementWidget)
	{
		SettlementWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsSettlementPanelOpen() const
{
	return SettlementWidget && SettlementWidget->IsPanelOpen();
}

void ALFPlayerController::ToggleMission()
{
	if (!IsLocalController())
	{
		return;
	}

	if (MissionWidget && MissionWidget->IsPanelOpen())
	{
		CloseMission();
		return;
	}
	if (ChatWidget && ChatWidget->IsChatOpen())
	{
		CloseChat();
	}
	if (TradeWidget && TradeWidget->IsPanelOpen())
	{
		CloseTrade();
	}
	if (SettingsWidget && SettingsWidget->IsPanelOpen())
	{
		CloseSettings();
	}
	if (InventoryWidget && InventoryWidget->IsPanelOpen())
	{
		CloseInventory();
	}
	if (MapWidget && MapWidget->IsPanelOpen())
	{
		CloseMap();
	}
	if (CraftingWidget && CraftingWidget->IsPanelOpen())
	{
		CloseCrafting();
	}
	if (SocialWidget && SocialWidget->IsPanelOpen())
	{
		CloseSocial();
	}
	if (CharacterSheetWidget && CharacterSheetWidget->IsPanelOpen())
	{
		CloseCharacterSheet();
	}
	if (SettlementWidget && SettlementWidget->IsPanelOpen())
	{
		CloseSettlement();
	}
	OpenMission();
}

void ALFPlayerController::OpenMission()
{
	PlayUiSound();
	if (!IsLocalController())
	{
		return;
	}

	if (!MissionWidget)
	{
		MissionWidget = CreateWidget<ULFMissionWidget>(this, ULFMissionWidget::StaticClass());
		if (MissionWidget)
		{
			MissionWidget->AddToViewport(24);
		}
	}
	if (!MissionWidget)
	{
		return;
	}

	MissionWidget->SetPanelOpen(true);
	bShowMouseCursor = true;

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetWidgetToFocus(MissionWidget->TakeWidget());
	SetInputMode(Mode);
}

void ALFPlayerController::CloseMission()
{
	PlayUiSound();
	if (MissionWidget)
	{
		MissionWidget->SetPanelOpen(false);
	}
	if (IsLocalController())
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
}

bool ALFPlayerController::IsMissionPanelOpen() const
{
	return MissionWidget && MissionWidget->IsPanelOpen();
}
