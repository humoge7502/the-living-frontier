#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "LFPersistenceComponent.generated.h"

class ALivingFrontierCharacter;
class ULFNakamaClient;

/** Where the persistence layer currently is, for the HUD and for test assertions. */
UENUM()
enum class ELFPersistenceState : uint8
{
	Disabled,
	Connecting,
	Loading,
	Ready,
	Failed
};

/**
 * Saves and restores one character's authoritative state to Nakama/PostgreSQL.
 *
 * Runs on the server only: the server owns gameplay state, so it also owns the write. Clients
 * never talk to the backend about inventory. Every save carries a fresh idempotency key and a
 * strictly increasing sequence, so a retry cannot duplicate a mutation and a stale write is
 * refused by the backend rather than silently overwriting newer data.
 */
UCLASS(ClassGroup = (LivingFrontier), meta = (BlueprintSpawnableComponent))
class LFGAMEPLAY_API ULFPersistenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULFPersistenceComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Marks the character dirty; the write happens after a short debounce. */
	void MarkDirty();

	/** Forces an immediate write (used on logout and by tests). */
	void SaveNow();

	ELFPersistenceState GetState() const { return State; }

	/** Human-readable status for the HUD, e.g. "saved seq 4" or "offline". */
	FString GetStatusText() const { return StatusText; }

	/** Exposed for tests: the document this component would send right now. */
	void BuildDocument(struct FLFNakamaCharacterDoc& OutDoc) const;

	/** Applies a loaded document to the owning character. Server-only. */
	void ApplyDocumentToOwner(const struct FLFNakamaCharacterDoc& Doc);

	/** Stable per-player character id derived from the owning controller. */
	static FString MakeCharacterId(const FString& RawPlayerIdentity);
	static FString MakeAccountEmail(const FString& RawPlayerIdentity, const FString& Domain);

	/**
	 * Resolves the authoritative player identity from the possessed pawn's PlayerState name.
	 * Returns false until the pawn is possessed and named (a real identity must never be
	 * replaced by a shared placeholder).
	 */
	bool ResolvePlayerIdentity(FString& OutIdentity) const;

private:
	void ConnectAndLoad();
	void HandleAuthResult(bool bSuccess, const FString& Error);
	void HandleLoadedDocument(bool bTransportOk, const FString& JsonPayload);
	void SendDocument();
	void OnSaveResult(const struct FLFNakamaRpcResult& Result);

	ALivingFrontierCharacter* GetCharacter() const;

	UPROPERTY()
	TObjectPtr<ULFNakamaClient> NakamaClient;

	ELFPersistenceState State = ELFPersistenceState::Disabled;
	FString StatusText = TEXT("persistence off");

	FString CharacterId;
	FString IdempotencyKey;
	int32 Sequence = 1;
	int32 LastStoredSequence = 0;

	bool bDirty = false;
	float SecondsSinceDirty = 0.f;
	bool bSaveInFlight = false;
	/** Guards against a partial load being overwritten by a save before it arrives. */
	bool bLoadCompleted = false;
	int32 SaveRetriesLeft = 1;
	int32 IdentityAttempts = 0;
	FTimerHandle IdentityRetryTimer;
};
