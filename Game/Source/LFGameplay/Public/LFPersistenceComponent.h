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

	/**
	 * Runs Next once this character's pending changes have been written to the backend. If a
	 * save is in flight or the document is dirty, Next is deferred until it has settled
	 * (a dirty document is saved immediately, bypassing the debounce). When nothing is pending,
	 * or the component is not Ready, Next runs synchronously.
	 *
	 * Used before trade offers/accepts: the backend settles a trade against the STORED
	 * documents, so recent in-memory gains (credits from discoveries/missions, crafted items)
	 * must be stored first - otherwise the post-trade ReloadAfterTrade replaces the local copy
	 * with the older stored document and the unsaved gains are lost (observed 2026-12-29:
	 * partner's 70 earned credits were wiped when a trade settled 2 s after First Light).
	 */
	void FlushSavesThen(TFunction<void()> Next);

	ELFPersistenceState GetState() const { return State; }

	/** Highest sequence the backend has acknowledged for this character; 0 until a save lands. */
	int32 GetLastStoredSequence() const { return LastStoredSequence; }

	/** The character id this component loaded or saves under (empty until an identity resolves). */
	const FString& GetCharacterId() const { return CharacterId; }

	/** Human-readable status for the HUD, e.g. "saved seq 4" or "offline". */
	FString GetStatusText() const { return StatusText; }

	/** Exposed for tests: the document this component would send right now. */
	void BuildDocument(struct FLFNakamaCharacterDoc& OutDoc) const;

	/** Applies a loaded document to the owning character. Server-only. */
	void ApplyDocumentToOwner(const struct FLFNakamaCharacterDoc& Doc);

	/**
	 * Server-only. Called when the game server receives the signed-in account session for this
	 * character's controller. If the component was waiting for it, the account-backed load starts.
	 */
	void OnAccountSessionAvailable();
	/** Server-only. Reverts to the guest/dev character after a sign-out. */
	void OnAccountSessionCleared();

	/**
	 * Server-only. Submits lf_trade_offer as this character's authenticated account (the offerer):
	 * giveCredits leaves the offerer's balance immediately into the trade escrow. OnDone runs on
	 * the game thread with whether the backend accepted the offer and a short message.
	 */
	void TradeOffer(const FString& TradeId, const FString& PartnerUserId, const FString& PartnerCharacterId,
		int32 GiveCredits, int32 RequestCredits, TFunction<void(bool, const FString&)> OnDone);

	/** Server-only. Accepts a pending trade as this character (the counterparty). */
	void TradeAccept(const FString& TradeId, const FString& OwnerUserId, TFunction<void(bool, const FString&)> OnDone);

	/** Server-only. Cancels a pending trade as this character's account (either party may). */
	void TradeCancel(const FString& TradeId, const FString& OwnerUserId, TFunction<void(bool, const FString&)> OnDone);

	/** The authenticated backend account id for this character, empty when offline. */
	FString GetAccountUserId() const;

	/**
	 * Server-only. Calls a backend RPC through this character's own authenticated Nakama session
	 * and hands back the raw JSON reply (transport flag + payload). The client reaches this only
	 * through ALFPlayerController::ServerBackendRpc, whose RPC-id allowlist (lf_guild_* + lf_market_*) keeps it
	 * from becoming an open proxy to every backend RPC.
	 */
	void CallBackendRpc(const FString& RpcId, const FString& JsonPayload, TFunction<void(bool, const FString&)> OnDone);

	/**
	 * Server-only. Re-reads this character's stored document after a trade changed it on the
	 * backend, so the next save cannot overwrite the traded credits with stale local state.
	 * Deliberately does not restore the stored position: the player stays where they are.
	 */
	void ReloadAfterTrade();

	/**
	 * Client -> server trade requests. The client never names a counterparty or a trade id: the
	 * server picks the partner, generates the id, and each side's own signed-in persistence
	 * client calls the backend, so the RPC's authenticated account is the acting player's.
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRequestTrade(int32 InGiveCredits, int32 InRequestCredits);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerAcceptTrade();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerCancelTrade();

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
	void ApplyAccountSessionChange();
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
	/** Revision of the stored economy fields (credits/inventory) this local copy was built from. */
	int32 EconomyRevision = 0;

	bool bDirty = false;
	float SecondsSinceDirty = 0.f;
	bool bSaveInFlight = false;
	/** A FlushSavesThen caller is waiting for the pending writes to settle. */
	bool bFlushWaiting = false;
	/** Callback run once the flush completes (see FlushSavesThen). */
	TFunction<void()> FlushDoneCallback;
	/** Guards against a partial load being overwritten by a save before it arrives. */
	bool bLoadCompleted = false;
	int32 SaveRetriesLeft = 1;
	int32 IdentityAttempts = 0;
	/** KI-047: bounded retries of the dev-bridge sign-in after a failed auth (socket error at start). */
	int32 AuthRetryAttempts = 0;
	FTimerHandle IdentityRetryTimer;

	/** True once this component is loading/saving through the signed-in account session. */
	bool bUsingAccountSession = false;
	/** Display name chosen for the selected character (the account's own name, not "Acct-..."). */
	FString AccountCharacterName;
	/** How many 0.5 s ticks we have waited for the account session to reach the server. */
	int32 AccountSessionWaitAttempts = 0;
	/** Set while an account switch is queued for the next tick. */
	bool bAccountSessionChangePending = false;
	FTimerHandle AccountSwitchTimer;
};
