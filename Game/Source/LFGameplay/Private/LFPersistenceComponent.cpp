#include "LFPersistenceComponent.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "LFBackendConfig.h"
#include "LFGameplay.h"
#include "LFNakamaClient.h"
#include "LivingFrontierCharacter.h"
#include "Misc/Guid.h"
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

	CharacterId = MakeCharacterId(FString());
	if (CharacterId.IsEmpty())
	{
		State = ELFPersistenceState::Failed;
		StatusText = TEXT("no player identity yet");
		// Retry shortly: on spawn the controller/player state may not be replicated yet.
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ULFPersistenceComponent::ConnectAndLoad);
		return;
	}

	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("connecting");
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
	FString Identity = RawPlayerIdentity;
	if (Identity.IsEmpty())
	{
		Identity = TEXT("local");
	}
	return FString::Printf(TEXT("char_%s"), *SanitizeIdPart(Identity));
}

FString ULFPersistenceComponent::MakeAccountEmail(const FString& RawPlayerIdentity, const FString& Domain)
{
	FString Identity = RawPlayerIdentity.IsEmpty() ? TEXT("local") : RawPlayerIdentity;
	return FString::Printf(TEXT("%s@%s"), *SanitizeIdPart(Identity).ToLower(), *Domain);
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

	// Resolve the player identity now that the pawn has a controller.
	ALivingFrontierCharacter* Character = GetCharacter();
	APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;

	FString RawIdentity;
	if (PC && PC->PlayerState && !PC->PlayerState->GetPlayerName().IsEmpty())
	{
		RawIdentity = PC->PlayerState->GetPlayerName();
	}
	else
	{
		RawIdentity = TEXT("local");
	}

	CharacterId = MakeCharacterId(RawIdentity);
	const FString Email = MakeAccountEmail(RawIdentity, Config->DevEmailDomain);

	if (!NakamaClient)
	{
		NakamaClient = NewObject<ULFNakamaClient>(this);
	}
	NakamaClient->Configure(Config->NakamaBaseUrl, Config->NakamaServerKey);

	State = ELFPersistenceState::Connecting;
	StatusText = TEXT("authenticating");

	// Authenticate then load: the load callback decides the next state. Failure is not fatal —
	// the game keeps playing in memory exactly as it did before persistence existed.
	NakamaClient->AuthenticateAndConnect(Email, Config->DevPassword,
		FLFNakamaAuthDone::CreateUObject(this, &ULFPersistenceComponent::HandleAuthResult));
}

void ULFPersistenceComponent::HandleAuthResult(bool bSuccess, const FString& Error)
{
	if (!bSuccess)
	{
		State = ELFPersistenceState::Failed;
		StatusText = FString::Printf(TEXT("offline: %s"), *Error);
		UE_LOG(LogLFGameplay, Warning, TEXT("Persistence offline for %s: %s"), *CharacterId, *Error);
		return;
	}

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
		StatusText = FString::Printf(TEXT("loaded seq %d"), Doc.Seq);
	}
	else
	{
		LastStoredSequence = 0;
		StatusText = TEXT("new character");
	}

	// Continue the sequence from what the server already has, so the first save cannot be
	// rejected as stale and cannot rewind stored progress.
	Sequence = FMath::Max(Sequence, LastStoredSequence + 1);
	State = ELFPersistenceState::Ready;
	bLoadCompleted = true;
	UE_LOG(LogLFGameplay, Log, TEXT("Persistence ready for %s (%s)"), *CharacterId, *StatusText);
}

void ULFPersistenceComponent::ApplyDocumentToOwner(const FLFNakamaCharacterDoc& Doc)
{
	ALivingFrontierCharacter* Character = GetCharacter();
	if (!Character || !Character->HasAuthority())
	{
		return;
	}

	Character->RestorePersistedState(Doc.bHasScanner, Doc.Inventory, Doc.Position);

	if (!Doc.Position.IsNearlyZero())
	{
		Character->SetActorLocation(Doc.Position, false, nullptr, ETeleportType::TeleportPhysics);
	}
	UE_LOG(LogLFGameplay, Log, TEXT("Restored %s: %d stack(s), scanner=%s, seq %d"),
		*Doc.CharacterId, Doc.Inventory.Num(), Doc.bHasScanner ? TEXT("yes") : TEXT("no"), Doc.Seq);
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
	OutDoc.CharacterName = CharacterId;
	OutDoc.Level = 1;
	OutDoc.Xp = 0;
	OutDoc.bHasScanner = Character->HasScanner();
	OutDoc.Position = Character->GetActorLocation();

	for (const FLFNakamaItemStack& Stack : Character->ExportInventoryForPersistence())
	{
		OutDoc.Inventory.Add(Stack);
	}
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

void ULFPersistenceComponent::SendDocument()
{
	if (!NakamaClient || !NakamaClient->IsConnected())
	{
		State = ELFPersistenceState::Failed;
		StatusText = TEXT("save failed: socket closed");
		return;
	}

	FLFNakamaCharacterDoc Doc;
	BuildDocument(Doc);
	if (Doc.CharacterId.IsEmpty())
	{
		return;
	}
	IdempotencyKey = Doc.IdempotencyKey;

	bSaveInFlight = true;
	StatusText = FString::Printf(TEXT("saving seq %d"), Sequence);

	NakamaClient->SaveCharacter(Doc, [this](const FLFNakamaRpcResult& Result)
	{
		bSaveInFlight = false;
		OnSaveResult(Result);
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

	if (SaveRetriesLeft > 0 && Result.Error != TEXT("client_validation_failed"))
	{
		--SaveRetriesLeft;
		Sequence = FMath::Max(Sequence, LastStoredSequence) + 1;
		SendDocument();
	}
}
