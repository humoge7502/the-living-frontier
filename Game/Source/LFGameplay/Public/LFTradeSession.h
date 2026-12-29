#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFTradeSession.generated.h"

class ULFPersistenceComponent;
class ALivingFrontierCharacter;

/**
 * Server-authoritative broker for one in-game player trade at a time.
 *
 * The backend already holds the real escrow (lf_trade_offer / lf_trade_accept / lf_trade_cancel
 * in Backend/nakama/index.js) and validates every balance and inventory move atomically. This
 * actor is only the glue the game was missing: it picks the counterparty, submits the RPCs
 * through each player's own authenticated persistence client, and mirrors enough state to every
 * client for a trade panel to show.
 *
 * The single-active-offer limit is deliberate for the first in-game trading surface: it keeps the
 * state machine small and makes "who is this offer for" unambiguous on screen.
 */
UCLASS()
class LFGAMEPLAY_API ALFTradeSession : public AActor
{
	GENERATED_BODY()

public:
	ALFTradeSession();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Finds the server's trade broker, or null when none exists (clients only look it up). */
	static ALFTradeSession* Get(const UWorld* World);

	/** The nearest other player worth offering to. Server-only. */
	static ALivingFrontierCharacter* FindNearbyCounterparty(const UWorld* World, const ALivingFrontierCharacter* Offerer, float MaxRangeCm);

	/**
	 * Server-only. Called by a player's persistence component when that player asks to trade.
	 * ExplicitPartner is only for the test harness: it names the counterparty directly instead of
	 * using the nearest-player rule, which can pick the wrong client while its own movement
	 * replication is still undoing a probe teleport.
	 */
	void HandleOfferRequest(ULFPersistenceComponent* Requester, int32 GiveCredits, int32 RequestCredits,
		ALivingFrontierCharacter* ExplicitPartner = nullptr);

	/** Server-only. Called when the named counterparty accepts the pending offer. */
	void HandleAcceptRequest(ULFPersistenceComponent* Requester);

	/** Server-only. Called when either party cancels the pending offer. */
	void HandleCancelRequest(ULFPersistenceComponent* Requester);

	/**
	 * Server-only. The persistence component of the offerer / partner of the currently pending
	 * offer (null when there is no pending offer or the component is gone). The test harness uses
	 * these to cancel a probe offer as its ACTUAL offerer: both clients fire the replicated
	 * ServerRequestTrade, so the pending offer may belong to the other client than the probe's
	 * own - cancelling as the probe's client is refused ("Only a party to this trade can cancel
	 * it") and the still-pending trade then blocks the chained accept wire probe (KI-035).
	 */
	ULFPersistenceComponent* GetPendingOfferer() const;
	ULFPersistenceComponent* GetPendingPartner() const;

	/** True while an offer is outstanding and can still be accepted or cancelled. */
	UPROPERTY(Replicated)
	bool bTradePending = false;

	/** True once any offer has been made in this session (pending or finished). */
	UPROPERTY(Replicated)
	bool bHasTrade = false;

	UPROPERTY(Replicated)
	FString OffererName;

	UPROPERTY(Replicated)
	FString PartnerName;

	UPROPERTY(Replicated)
	int32 GiveCredits = 0;

	UPROPERTY(Replicated)
	int32 RequestCredits = 0;

	/** "pending", "accepted", "cancelled", or "" before any offer. */
	UPROPERTY(Replicated)
	FString TradeStatus;

	/** Last outcome/refusal text shown in the trade panel. */
	UPROPERTY(Replicated)
	FString TradeMessage;

private:
	void SetMessage(const FString& Message);

	/** Server-only trade record identity and parties. */
	FString TradeId;
	FString OffererUserId;
	/** True while the offer RPC is in flight; guards against a second request racing it. */
	bool bRequestInFlight = false;
	TWeakObjectPtr<ULFPersistenceComponent> OffererComponent;
	TWeakObjectPtr<ULFPersistenceComponent> PartnerComponent;
};
