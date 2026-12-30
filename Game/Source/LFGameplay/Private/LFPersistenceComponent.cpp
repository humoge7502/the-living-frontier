#include "LFPersistenceComponent.h"

#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "LFBackendConfig.h"
#include "LFGameplay.h"
#include "LFNakamaClient.h"
#include "LFPlayerController.h"
#include "LFTradeSession.h"
#include "LivingFrontierCharacter.h"
#include "Misc/Guid.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"

namespace
{
	/** Deterministic, backend-safe id: [A-Za-z0-9_-]{1,40}, stable across reconnects. */
	FString SanitizeIdPart(const FString& Raw)
	{
		FString Out;
		Out.Reserve(Raw.Len());
		for (const TCHAR Ch : Raw)
		{
			if (FChar::IsAlnum(Ch) || Ch == TEXT('_') || Ch == TEXT('-'))
			{
				Out.AppendChar(Ch);
			}
			else
			{
				Out.AppendChar(TEXT('_'));
			}
		}
		if (Out.IsEmpty())
		{
			Out = TEXT("anon");
		}
		return Out.Left(32);
	}

	FString MakeIdempotencyKey()
	{
		// Unique per attempt: a retried key is refused by the backend as a duplicate, which is
		// exactly what we want if the first attempt actually landed.
		return FString::Printf(TEXT("k%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(18));
	}
}

ULFPersistenceComponent::ULFPersistenceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// Saves are cheap and debounced; no need to tick every frame.
	PrimaryComponentTick.TickInterval = 0.25f;
	// Trade requests are Server RPCs on this component; a component must opt into replication
	// for its RPCs to be callable from the owning client's pawn.
	SetIsReplicatedByDefault(true);
}

ALivingFrontierCharacter* ULFPersistenceComponent::GetCharacter() const
{
	return Cast<ALivingFrontierCharacter>(GetOwner());
}

void ULFPersistenceComponent::BeginPlay()
{
	Super::BeginPlay();

	const ULFBackendConfig* Config = GetDefault<ULFBackendConfig>();
	if (!Config || !Config->bEnablePersistence)
	{
		State = ELFPersistenceState::Disabled;
		StatusText = TEXT("persistence disabled");
		SetComponentTickEnabled(false);
		return;
	}

	// Only the server persists. A client that wrote its own inventory would defeat authority.
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		State = ELFPersistenceState::Disabled;
		StatusText = TEXT("client (server owns saves)");
		SetComponentTickEnabled(false);
		return;
	}

	// Identity is NOT resolvable here: a pawn begins play before it is possessed, so its
	// controller (and therefore its PlayerState name) is still null. ConnectAndLoad waits for a
	// real identity instead of falling back to a shared placeholder, which is what previously
	// made every player the same character (char_local).
	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("waiting for player identity");
	ConnectAndLoad();
}

void ULFPersistenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Best effort: flush anything pending so a clean shutdown does not lose progress.
	if (bDirty && State == ELFPersistenceState::Ready)
	{
		SaveNow();
	}
	Super::EndPlay(EndPlayReason);
}

FString ULFPersistenceComponent::MakeCharacterId(const FString& RawPlayerIdentity)
{
	// No placeholder fallback: an empty identity must stay empty so the caller keeps waiting.
	// Substituting a shared default here collapsed every player onto one character.
	if (RawPlayerIdentity.IsEmpty())
	{
		return FString();
	}
	return FString::Printf(TEXT("char_%s"), *SanitizeIdPart(RawPlayerIdentity));
}

FString ULFPersistenceComponent::MakeAccountEmail(const FString& RawPlayerIdentity, const FString& Domain)
{
	if (RawPlayerIdentity.IsEmpty())
	{
		return FString();
	}
	return FString::Printf(TEXT("%s@%s"), *SanitizeIdPart(RawPlayerIdentity).ToLower(), *Domain);
}

bool ULFPersistenceComponent::ResolvePlayerIdentity(FString& OutIdentity) const
{
	// The server owns identity: it is the name the game mode assigned to the controller's
	// PlayerState (from the URL `?Name=` option or the mode's default), not anything a client
	// can choose at save time.
	const ALivingFrontierCharacter* Character = GetCharacter();
	const APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!PC || !PC->PlayerState)
	{
		return false;
	}

	const FString Name = PC->PlayerState->GetPlayerName();
	if (Name.IsEmpty())
	{
		return false;
	}

	OutIdentity = Name;
	return true;
}

void ULFPersistenceComponent::ConnectAndLoad()
{
	const ULFBackendConfig* Config = GetDefault<ULFBackendConfig>();
	if (!Config)
	{
		State = ELFPersistenceState::Failed;
		StatusText = TEXT("no backend config");
		return;
	}

	// The pawn may begin play before it is possessed (its controller is null at BeginPlay), so
	// wait for a real identity rather than persisting under a shared placeholder.
	FString RawIdentity;
	if (!ResolvePlayerIdentity(RawIdentity))
	{
		++IdentityAttempts;
		if (IdentityAttempts < 60 && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(IdentityRetryTimer, this,
				&ULFPersistenceComponent::ConnectAndLoad, 1.f, false);
			State = ELFPersistenceState::Connecting;
			StatusText = TEXT("waiting for player identity");
			return;
		}
		State = ELFPersistenceState::Failed;
		StatusText = TEXT("no player identity");
		UE_LOG(LogLFGameplay, Warning, TEXT("Persistence disabled: no player identity after %d attempts."), IdentityAttempts);
		return;
	}

	CharacterId = MakeCharacterId(RawIdentity);

	// A signed-in account presents itself through a nickname starting with "Acct-" (see
	// ULFLocalPlayer::GetNickname). Its persistence must use the real Nakama session handed to
	// the controller by ServerProvideAccountSession, never the dev name bridge (KI-018). Wait
	// for that handoff rather than silently loading a different account's character.
	ALFPlayerController* LFPC = GetCharacter() ? Cast<ALFPlayerController>(GetCharacter()->GetController()) : nullptr;
	const bool bAccountLogin = RawIdentity.StartsWith(TEXT("Acct-"));
	if (LFPC && LFPC->HasAccountSession())
	{
		const FString& SelectedId = LFPC->GetSelectedCharacterId();
		if (SelectedId.IsEmpty())
		{
			State = ELFPersistenceState::Failed;
			StatusText = TEXT("no character selected");
			UE_LOG(LogLFGameplay, Warning, TEXT("Persistence: account user %s has no selected character; not saving."), *LFPC->GetAccountUserId());
			return;
		}

		bUsingAccountSession = true;
		CharacterId = SelectedId;
		AccountCharacterName = LFPC->GetSelectedCharacterName();

		const FString BaseUrl = Config->BuildBaseUrl();
		if (BaseUrl.IsEmpty())
		{
			State = ELFPersistenceState::Failed;
			StatusText = FString::Printf(TEXT("bad backend host '%s'"), *Config->NakamaHost);
			return;
		}
		if (NakamaClient)
		{
			NakamaClient->Disconnect();
		}
		NakamaClient = NewObject<ULFNakamaClient>(this);
		NakamaClient->Configure(BaseUrl, Config->NakamaServerKey);
		State = ELFPersistenceState::Connecting;
		StatusText = TEXT("joining account session");
		UE_LOG(LogLFGameplay, Log, TEXT("Persistence: using the signed-in account session for %s (user %s) - character '%s'."),
			*CharacterId, *LFPC->GetAccountUserId(), *AccountCharacterName);
		NakamaClient->AuthenticateWithSession(LFPC->GetAccountSessionToken(), LFPC->GetAccountUserId(),
			FLFNakamaAuthDone::CreateUObject(this, &ULFPersistenceComponent::HandleAuthResult));
		return;
	}
	if (bAccountLogin)
	{
		// The server's copy of the controller receives the session over a reliable RPC. Retry
		// briefly; never fall through to the dev account for an account login.
		++AccountSessionWaitAttempts;
		if (AccountSessionWaitAttempts < 40 && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(IdentityRetryTimer, this,
				&ULFPersistenceComponent::ConnectAndLoad, 0.5f, false);
			State = ELFPersistenceState::Connecting;
			StatusText = TEXT("waiting for account session");
			return;
		}
		State = ELFPersistenceState::Failed;
		StatusText = TEXT("account session not received");
		UE_LOG(LogLFGameplay, Warning, TEXT("Persistence disabled: account session for '%s' never reached the server."), *RawIdentity);
		return;
	}

	const FString Email = MakeAccountEmail(RawIdentity, Config->DevEmailDomain);

	if (!NakamaClient)
	{
		NakamaClient = NewObject<ULFNakamaClient>(this);
	}
	const FString BaseUrl = Config->BuildBaseUrl();
	if (BaseUrl.IsEmpty())
	{
		State = ELFPersistenceState::Failed;
		StatusText = FString::Printf(TEXT("bad backend host '%s'"), *Config->NakamaHost);
		UE_LOG(LogLFGameplay, Warning,
			TEXT("Persistence misconfigured: NakamaHost='%s' NakamaPort=%d produced no usable URL."),
			*Config->NakamaHost, Config->NakamaPort);
		return;
	}
	NakamaClient->Configure(BaseUrl, Config->NakamaServerKey);

	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("authenticating");

	// Authenticate then load: the load callback decides the next state. Failure is not fatal —
	// the game keeps playing in memory exactly as it did before persistence existed.
	NakamaClient->AuthenticateAndConnect(Email, Config->DevPassword,
		FLFNakamaAuthDone::CreateUObject(this, &ULFPersistenceComponent::HandleAuthResult));
}

void ULFPersistenceComponent::OnAccountSessionAvailable()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	ALFPlayerController* LFPC = GetCharacter() ? Cast<ALFPlayerController>(GetCharacter()->GetController()) : nullptr;
	if (!LFPC || !LFPC->HasAccountSession())
	{
		return;
	}
	if (bUsingAccountSession && CharacterId == LFPC->GetSelectedCharacterId()
		&& State != ELFPersistenceState::Failed)
	{
		return; // already connected (or connecting) to this account character
	}

	// Never tear down the old realtime socket inside a WebSocket callback: the front-end RPC
	// that triggered this may itself run inside the WebSockets manager tick, and closing a
	// socket from there mutates the manager's iterated array (ensure "Array has changed during
	// ranged-for iteration" was observed on the first end-to-end run). Defer the switch.
	bAccountSessionChangePending = true;
	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("switching to account character");
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(AccountSwitchTimer, this,
			&ULFPersistenceComponent::ApplyAccountSessionChange, 0.05f, false);
	}
}

void ULFPersistenceComponent::ApplyAccountSessionChange()
{
	bAccountSessionChangePending = false;
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	ALFPlayerController* LFPC = GetCharacter() ? Cast<ALFPlayerController>(GetCharacter()->GetController()) : nullptr;
	if (!LFPC || !LFPC->HasAccountSession())
	{
		return;
	}
	if (bUsingAccountSession && CharacterId == LFPC->GetSelectedCharacterId()
		&& State != ELFPersistenceState::Failed)
	{
		return;
	}

	// Switch to the account character. This can happen from "waiting for account session" or
	// from a guest (dev bridge) connection that started before the menu finished signing in.
	// Drop the guest connection first so it can never save over the account document; the
	// incoming account document then replaces the pawn's state.
	if (ULFNakamaClient* Previous = NakamaClient)
	{
		Previous->Disconnect();
	}
	NakamaClient = nullptr;
	bUsingAccountSession = false;
	bLoadCompleted = false;
	CharacterId.Reset();
	AccountCharacterName.Reset();
	Sequence = 1;
	LastStoredSequence = 0;
	EconomyRevision = 0;
	bDirty = false;
	bSaveInFlight = false;
	SaveRetriesLeft = 1;
	IdentityAttempts = 0;
	AuthRetryAttempts = 0;
	AccountSessionWaitAttempts = 0;
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(IdentityRetryTimer);
	}
	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("switching to account character");
	ConnectAndLoad();
}

void ULFPersistenceComponent::OnAccountSessionCleared()
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (!bUsingAccountSession)
	{
		return;
	}
	if (ULFNakamaClient* Previous = NakamaClient)
	{
		Previous->Disconnect();
	}
	NakamaClient = nullptr;
	bUsingAccountSession = false;
	bLoadCompleted = false;
	CharacterId.Reset();
	AccountCharacterName.Reset();
	Sequence = 1;
	LastStoredSequence = 0;
	EconomyRevision = 0;
	bDirty = false;
	bSaveInFlight = false;
	SaveRetriesLeft = 1;
	IdentityAttempts = 0;
	AuthRetryAttempts = 0;
	AccountSessionWaitAttempts = 0;
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(IdentityRetryTimer);
	}
	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("switching to guest character");
	ConnectAndLoad();
}

void ULFPersistenceComponent::HandleAuthResult(bool bSuccess, const FString& Error)
{
	if (!bSuccess)
	{
		// KI-047: the first dev-bridge sign-in after process start can fail with a transient
		// transport error ("socket error") even though the backend is up. Retry a few times
		// before giving up for the whole session. The real-account path (session token) is
		// not retried here.
		if (!bUsingAccountSession && AuthRetryAttempts < 6 && GetWorld())
		{
			++AuthRetryAttempts;
			if (NakamaClient)
			{
				NakamaClient->Disconnect();
				NakamaClient = nullptr;
			}
			State = ELFPersistenceState::Connecting;
			StatusText = FString::Printf(TEXT("auth retry %d/6 (%s)"), AuthRetryAttempts, *Error);
			UE_LOG(LogLFGameplay, Warning, TEXT("Persistence auth failed for %s (%s); retry %d/6 in 2 s."), *CharacterId, *Error, AuthRetryAttempts);
			GetWorld()->GetTimerManager().SetTimer(IdentityRetryTimer, this, &ULFPersistenceComponent::ConnectAndLoad, 2.f, false);
			return;
		}
		State = ELFPersistenceState::Failed;
		StatusText = FString::Printf(TEXT("offline: %s"), *Error);
		UE_LOG(LogLFGameplay, Warning, TEXT("Persistence offline for %s after %d auth retries: %s"), *CharacterId, AuthRetryAttempts, *Error);
		return;
	}

	AuthRetryAttempts = 0;
	State = ELFPersistenceState::Loading;
	StatusText = TEXT("loading character");

	NakamaClient->CallRpc(TEXT("lf_load_character"),
		FString::Printf(TEXT("{\"characterId\":\"%s\"}"), *CharacterId),
		FLFNakamaRpcDone::CreateUObject(this, &ULFPersistenceComponent::HandleLoadedDocument));
}

void ULFPersistenceComponent::HandleLoadedDocument(bool bTransportOk, const FString& JsonPayload)
{
	FLFNakamaCharacterDoc Doc;
	const FLFNakamaRpcResult Result = ULFNakamaClient::ParseLoadResponse(JsonPayload, Doc);

	if (!bTransportOk || !Result.bTransportOk || !Result.bServerOk)
	{
		// A failed load must not be mistaken for "new character": saving here would overwrite
		// real stored progress with an empty inventory.
		State = ELFPersistenceState::Failed;
		StatusText = FString::Printf(TEXT("load failed: %s"), *Result.Error);
		UE_LOG(LogLFGameplay, Warning, TEXT("Character load failed for %s: %s %s"),
			*CharacterId, *Result.Error, *Result.Message);
		return;
	}

	if (Result.bFound)
	{
		ApplyDocumentToOwner(Doc);
		LastStoredSequence = Doc.Seq;
		EconomyRevision = Doc.EconomyRevision;
		StatusText = FString::Printf(TEXT("loaded seq %d"), Doc.Seq);
	}
	else
	{
		LastStoredSequence = 0;
		EconomyRevision = 0;
		StatusText = TEXT("new character");
	}

	// Continue the sequence from what the server already has, so the first save cannot be
	// rejected as stale and cannot rewind stored progress.
	Sequence = FMath::Max(Sequence, LastStoredSequence + 1);
	State = ELFPersistenceState::Ready;
	bLoadCompleted = true;
	UE_LOG(LogLFGameplay, Log, TEXT("Persistence ready for %s (%s)"), *CharacterId, *StatusText);

	if (!Result.bFound)
	{
		// A brand-new character has no backend row until its first save. Trade and social RPCs
		// require both characters to exist, so a fresh player could not trade ("character_not_found:
		// both characters must exist") until they happened to change something. Persist the
		// initial document now, through the normal debounced dirty path.
		MarkDirty();
	}
}

void ULFPersistenceComponent::ApplyDocumentToOwner(const FLFNakamaCharacterDoc& Doc)
{
	ALivingFrontierCharacter* Character = GetCharacter();
	if (!Character || !Character->HasAuthority())
	{
		return;
	}

	Character->RestorePersistedState(Doc.bHasScanner, Doc.Inventory, Doc.Position);
	Character->RestoreCredits(Doc.Credits);
	Character->RestoreProgression(Doc.Level, Doc.Xp);

	// Discovery journal is restored last: RestorePersistedState resets inventory/scanner but
	// deliberately does not touch the journal, so the two restore paths stay independent.
	Character->RestoreDiscoveries(Doc.Discoveries);
	// Completed mission ids are server-decided and persisted with the character, so a returning
	// player keeps their one-time mission rewards and the chain does not re-award on next login.
	Character->RestoreMissions(Doc.Missions);

	if (!Doc.Position.IsNearlyZero())
	{
		if (ALivingFrontierCharacter::IsPositionInPlayableWorld(Doc.Position))
		{
			Character->SetActorLocation(Doc.Position, false, nullptr, ETeleportType::TeleportPhysics);
		}
		else
		{
			// KI-024: a stored position above the world (Z ~98,650 was observed) would put the
			// pawn straight back into free fall on every login, no matter where PlayerStart is.
			// Keep the spawn point the game mode chose instead of replaying the bad position.
			UE_LOG(LogLFGameplay, Warning,
				TEXT("Restored %s: stored position %s is outside the playable world; pawn stays at spawn."),
				*Doc.CharacterId, *Doc.Position.ToCompactString());
		}
	}
	UE_LOG(LogLFGameplay, Log, TEXT("Restored %s: %d stack(s), scanner=%s, credits=%d, level=%d xp=%d, seq %d"),
		*Doc.CharacterId, Doc.Inventory.Num(), Doc.bHasScanner ? TEXT("yes") : TEXT("no"),
		Doc.Credits, Doc.Level, Doc.Xp, Doc.Seq);
}

void ULFPersistenceComponent::BuildDocument(FLFNakamaCharacterDoc& OutDoc) const
{
	OutDoc = FLFNakamaCharacterDoc();

	const ALivingFrontierCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	OutDoc.CharacterId = CharacterId;
	OutDoc.IdempotencyKey = IdempotencyKey;
	OutDoc.Seq = Sequence;
	OutDoc.EconomyRevision = EconomyRevision;
	// Backend MAX_NAME is 32; CharacterId can be "char_" + 32 = 37, so truncate to the contract.
	// An account character saves under the display name chosen at creation, not its id.
	const FString ChosenName = bUsingAccountSession && !AccountCharacterName.IsEmpty()
		? AccountCharacterName
		: CharacterId.Left(32);
	OutDoc.CharacterName = ChosenName.Left(32);
	OutDoc.Level = Character->GetProgressionLevel();
	OutDoc.Xp = Character->GetXp();
	OutDoc.Credits = Character->GetCredits();
	OutDoc.bHasScanner = Character->HasScanner();
	// Never write an out-of-world position: a save captured mid-fall would otherwise be
	// restored on the next login and put the player above the basin again (KI-024).
	const FVector CurrentPosition = Character->GetActorLocation();
	OutDoc.Position = ALivingFrontierCharacter::IsPositionInPlayableWorld(CurrentPosition)
		? CurrentPosition
		: FVector(0.f, 0.f, 150.f);

	for (const FLFNakamaItemStack& Stack : Character->ExportInventoryForPersistence())
	{
		OutDoc.Inventory.Add(Stack);
	}

	// The journal is part of the same document as the inventory: one save, one sequence, so a
	// discovery can never be applied without the progress that earned it.
	OutDoc.Discoveries = Character->GetDiscoveries();
	OutDoc.Missions = Character->GetCompletedMissions();
}

void ULFPersistenceComponent::MarkDirty()
{
	if (State != ELFPersistenceState::Ready || !bLoadCompleted)
	{
		return;
	}
	bDirty = true;
	SecondsSinceDirty = 0.f;
}

void ULFPersistenceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// FlushSavesThen (trade path): finish the pending writes before running the waiting
	// callback. A dirty document is saved immediately instead of waiting for the debounce.
	if (bFlushWaiting)
	{
		if (bSaveInFlight)
		{
			return;
		}
		if (State == ELFPersistenceState::Ready && bDirty)
		{
			SaveNow();
			return;
		}
		bFlushWaiting = false;
		TFunction<void()> Next = MoveTemp(FlushDoneCallback);
		FlushDoneCallback = nullptr;
		if (Next)
		{
			Next();
		}
		return;
	}

	if (State != ELFPersistenceState::Ready || !bDirty || bSaveInFlight)
	{
		return;
	}

	const ULFBackendConfig* Config = GetDefault<ULFBackendConfig>();
	const float Debounce = Config ? Config->SaveDebounceSeconds : 2.f;

	SecondsSinceDirty += DeltaTime;
	if (SecondsSinceDirty >= Debounce)
	{
		SaveNow();
	}
}

void ULFPersistenceComponent::SaveNow()
{
	if (State != ELFPersistenceState::Ready || !NakamaClient || bSaveInFlight)
	{
		return;
	}

	bDirty = false;
	SecondsSinceDirty = 0.f;
	SendDocument();
}

void ULFPersistenceComponent::FlushSavesThen(TFunction<void()> Next)
{
	if (State != ELFPersistenceState::Ready || !NakamaClient || !NakamaClient->IsConnected() || bFlushWaiting)
	{
		if (Next)
		{
			Next();
		}
		return;
	}
	if (!bDirty && !bSaveInFlight)
	{
		if (Next)
		{
			Next();
		}
		return;
	}
	FlushDoneCallback = MoveTemp(Next);
	bFlushWaiting = true;
	if (bDirty && !bSaveInFlight)
	{
		SaveNow();
	}
}

void ULFPersistenceComponent::SendDocument()
{
	if (!NakamaClient || !NakamaClient->IsConnected())
	{
		State = ELFPersistenceState::Failed;
		StatusText = TEXT("save failed: socket closed");
		return;
	}

	// A fresh key per save attempt, generated BEFORE the document is built: the document carries
	// this key and the backend checks it the moment the RPC arrives. Previously the document was
	// built with the (still empty) member key and then the member was assigned from the document,
	// so every save was rejected locally as client_validation_failed and never reached Nakama.
	IdempotencyKey = MakeIdempotencyKey();

	FLFNakamaCharacterDoc Doc;
	BuildDocument(Doc);
	if (Doc.CharacterId.IsEmpty())
	{
		return;
	}

	bSaveInFlight = true;
	StatusText = FString::Printf(TEXT("saving seq %d"), Sequence);

	// The socket callback can fire after this component is gone; capture a weak pointer rather
	// than a raw `this`.
	TWeakObjectPtr<ULFPersistenceComponent> WeakThis(this);
	NakamaClient->SaveCharacter(Doc, [WeakThis](const FLFNakamaRpcResult& Result)
	{
		if (ULFPersistenceComponent* Self = WeakThis.Get())
		{
			Self->bSaveInFlight = false;
			Self->OnSaveResult(Result);
		}
	});
}

void ULFPersistenceComponent::OnSaveResult(const FLFNakamaRpcResult& Result)
{
	if (Result.bServerOk)
	{
		LastStoredSequence = FMath::Max(LastStoredSequence, Result.StoredSeq);
		// Next save must use a higher sequence than anything stored.
		Sequence = FMath::Max(Sequence, LastStoredSequence) + 1;
		StatusText = Result.bDuplicate
			? FString::Printf(TEXT("already saved seq %d"), Result.StoredSeq)
			: FString::Printf(TEXT("saved seq %d"), Result.StoredSeq);
		SaveRetriesLeft = 1;
		UE_LOG(LogLFGameplay, Log, TEXT("Save OK for %s: %s (applied=%s duplicate=%s)"),
			*CharacterId, *StatusText,
			Result.bApplied ? TEXT("yes") : TEXT("no"),
			Result.bDuplicate ? TEXT("yes") : TEXT("no"));
		return;
	}

	// A rejected save is a real defect, not a transient hiccup: surface it and retry once with
	// a fresh sequence so a genuine race (someone else wrote first) can still converge.
	StatusText = FString::Printf(TEXT("save rejected: %s"), *Result.Error);
	UE_LOG(LogLFGameplay, Warning, TEXT("Save rejected for %s: %s %s"), *CharacterId, *Result.Error, *Result.Message);

	if (Result.Error == TEXT("economy_conflict"))
	{
		// A trade or transfer changed the stored credits/inventory while this save was being
		// built. Retrying the same snapshot would overwrite the escrow/payout (the KI-034
		// cause), so re-read the stored document first and let the debounced save follow with
		// the backend's values and its new economy revision.
		UE_LOG(LogLFGameplay, Warning, TEXT("Save for %s refused (economy_conflict) - reloading the stored character before saving again."), *CharacterId);
		ReloadAfterTrade();
		bDirty = true;
		SecondsSinceDirty = 0.f;
		return;
	}

	// Only transient races are worth a retry: a conflict or a stale sequence means someone else
	// wrote first and a fresh sequence can converge. Validation rejections are real defects and
	// must not burn the retry budget silently.
	if (SaveRetriesLeft > 0 && (Result.Error == TEXT("conflict") || Result.Error == TEXT("stale_sequence")))
	{
		--SaveRetriesLeft;
		Sequence = FMath::Max(Sequence, LastStoredSequence) + 1;
		SendDocument();
	}
}

namespace
{
	/**
	 * Trade RPCs answer {ok:true,...} or {ok:false,error,message}. Returns true only when the
	 * backend says the operation succeeded; OutMessage is a short human-readable result either
	 * way (for the trade panel).
	 */
	bool ParseTradeResultJson(const FString& Json, FString& OutMessage)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Object) || !Object.IsValid())
		{
			OutMessage = TEXT("backend returned an unreadable response");
			return false;
		}

		bool bOk = false;
		Object->TryGetBoolField(TEXT("ok"), bOk);
		if (bOk)
		{
			FString Status;
			Object->TryGetStringField(TEXT("status"), Status);
			bool bDuplicate = false;
			Object->TryGetBoolField(TEXT("duplicate"), bDuplicate);
			OutMessage = Status.IsEmpty() ? TEXT("accepted") : Status;
			return true;
		}

		FString Error;
		FString Message;
		Object->TryGetStringField(TEXT("error"), Error);
		Object->TryGetStringField(TEXT("message"), Message);
		OutMessage = Error.IsEmpty() ? Message : (Message.IsEmpty() ? Error : Error + TEXT(": ") + Message);
		return false;
	}
}

FString ULFPersistenceComponent::GetAccountUserId() const
{
	return NakamaClient ? NakamaClient->GetUserId() : FString();
}

void ULFPersistenceComponent::CallBackendRpc(const FString& RpcId, const FString& JsonPayload,
	TFunction<void(bool, const FString&)> OnDone)
{
	if (!NakamaClient || !NakamaClient->IsAuthenticated())
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("CallBackendRpc %s refused for %s: no authenticated Nakama client"), *RpcId, *CharacterId);
		if (OnDone) { OnDone(false, FString()); }
		return;
	}
	NakamaClient->CallRpc(RpcId, JsonPayload,
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& Json)
		{
			if (OnDone) { OnDone(bTransportOk, bTransportOk ? Json : FString()); }
		}));
}

void ULFPersistenceComponent::TradeOffer(const FString& TradeId, const FString& PartnerUserId,
	const FString& PartnerCharacterId, int32 GiveCredits, int32 RequestCredits,
	TFunction<void(bool, const FString&)> OnDone)
{
	if (!NakamaClient || !NakamaClient->IsAuthenticated() || CharacterId.IsEmpty())
	{
		if (OnDone) { OnDone(false, TEXT("not connected to the backend")); }
		return;
	}

	// Ids are generated server-side from the same sanitised inputs as the character ids
	// (MakeCharacterId), so embedding them as JSON strings cannot inject anything.
	const FString Payload = FString::Printf(
		TEXT("{\"tradeId\":\"%s\",\"partnerUserId\":\"%s\",\"fromCharacterId\":\"%s\",\"toCharacterId\":\"%s\",\"giveCredits\":%d,\"requestCredits\":%d}"),
		*TradeId, *PartnerUserId, *CharacterId, *PartnerCharacterId, GiveCredits, RequestCredits);

	UE_LOG(LogLFGameplay, Log, TEXT("Trade offer %s from %s to %s: give %d, request %d"),
		*TradeId, *CharacterId, *PartnerCharacterId, GiveCredits, RequestCredits);

	NakamaClient->CallRpc(TEXT("lf_trade_offer"), Payload,
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& JsonPayload)
		{
			FString Message;
			const bool bOk = bTransportOk && ParseTradeResultJson(JsonPayload, Message);
			if (!bTransportOk) { Message = TEXT("could not reach the backend"); }
			if (OnDone) { OnDone(bOk, Message); }
		}));
}

void ULFPersistenceComponent::TradeAccept(const FString& TradeId, const FString& OwnerUserId,
	TFunction<void(bool, const FString&)> OnDone)
{
	if (!NakamaClient || !NakamaClient->IsAuthenticated() || CharacterId.IsEmpty())
	{
		if (OnDone) { OnDone(false, TEXT("not connected to the backend")); }
		return;
	}

	const FString Payload = FString::Printf(
		TEXT("{\"tradeId\":\"%s\",\"ownerUserId\":\"%s\",\"toCharacterId\":\"%s\"}"),
		*TradeId, *OwnerUserId, *CharacterId);

	NakamaClient->CallRpc(TEXT("lf_trade_accept"), Payload,
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& JsonPayload)
		{
			FString Message;
			const bool bOk = bTransportOk && ParseTradeResultJson(JsonPayload, Message);
			if (!bTransportOk) { Message = TEXT("could not reach the backend"); }
			if (OnDone) { OnDone(bOk, Message); }
		}));
}

void ULFPersistenceComponent::TradeCancel(const FString& TradeId, const FString& OwnerUserId,
	TFunction<void(bool, const FString&)> OnDone)
{
	if (!NakamaClient || !NakamaClient->IsAuthenticated() || CharacterId.IsEmpty())
	{
		if (OnDone) { OnDone(false, TEXT("not connected to the backend")); }
		return;
	}

	const FString Payload = FString::Printf(
		TEXT("{\"tradeId\":\"%s\",\"ownerUserId\":\"%s\"}"), *TradeId, *OwnerUserId);

	NakamaClient->CallRpc(TEXT("lf_trade_cancel"), Payload,
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& JsonPayload)
		{
			FString Message;
			const bool bOk = bTransportOk && ParseTradeResultJson(JsonPayload, Message);
			if (!bTransportOk) { Message = TEXT("could not reach the backend"); }
			if (OnDone) { OnDone(bOk, Message); }
		}));
}

void ULFPersistenceComponent::ReloadAfterTrade()
{
	ALivingFrontierCharacter* Character = GetCharacter();
	if (State != ELFPersistenceState::Ready || !NakamaClient || !Character || !Character->HasAuthority())
	{
		return;
	}

	TWeakObjectPtr<ULFPersistenceComponent> WeakThis(this);
	NakamaClient->LoadCharacter(CharacterId,
		[WeakThis](const FLFNakamaRpcResult& Result, const FLFNakamaCharacterDoc& Doc)
		{
			ULFPersistenceComponent* Self = WeakThis.Get();
			ALivingFrontierCharacter* Owner = Self ? Cast<ALivingFrontierCharacter>(Self->GetOwner()) : nullptr;
			if (!Self || !Owner || !Result.bTransportOk || !Result.bServerOk || !Result.bFound)
			{
				return;
			}
			// A trade changed the stored credits/inventory. Replace the local copies so the next
			// save cannot send pre-trade values and undo the trade. The stored position is NOT
			// restored here: the player keeps standing where they are after a trade.
			Owner->RestorePersistedState(Doc.bHasScanner, Doc.Inventory, Owner->GetActorLocation());
			Owner->RestoreCredits(Doc.Credits);
			Owner->RestoreProgression(Doc.Level, Doc.Xp);
			Owner->RestoreDiscoveries(Doc.Discoveries);

			Self->LastStoredSequence = FMath::Max(Self->LastStoredSequence, Doc.Seq);
			Self->Sequence = FMath::Max(Self->Sequence, Self->LastStoredSequence + 1);
			Self->EconomyRevision = Doc.EconomyRevision;
			UE_LOG(LogLFGameplay, Log, TEXT("Reloaded %s after trade: credits=%d, seq %d"),
				*Self->CharacterId, Doc.Credits, Doc.Seq);
		});
}

bool ULFPersistenceComponent::ServerRequestTrade_Validate(int32 InGiveCredits, int32 InRequestCredits)
{
	// No negative or absurd amounts; the backend re-validates the same range independently.
	return InGiveCredits >= 0 && InRequestCredits >= 0
		&& InGiveCredits <= 1000000000 && InRequestCredits <= 1000000000;
}

void ULFPersistenceComponent::ServerRequestTrade_Implementation(int32 InGiveCredits, int32 InRequestCredits)
{
	if (ALFTradeSession* Session = ALFTradeSession::Get(GetWorld()))
	{
		Session->HandleOfferRequest(this, InGiveCredits, InRequestCredits);
	}
}

bool ULFPersistenceComponent::ServerAcceptTrade_Validate()
{
	// No payload: the server decides which offer (and whose) from its own record.
	return true;
}

void ULFPersistenceComponent::ServerAcceptTrade_Implementation()
{
	if (ALFTradeSession* Session = ALFTradeSession::Get(GetWorld()))
	{
		Session->HandleAcceptRequest(this);
	}
}

bool ULFPersistenceComponent::ServerCancelTrade_Validate()
{
	return true;
}

void ULFPersistenceComponent::ServerCancelTrade_Implementation()
{
	if (ALFTradeSession* Session = ALFTradeSession::Get(GetWorld()))
	{
		Session->HandleCancelRequest(this);
	}
}
