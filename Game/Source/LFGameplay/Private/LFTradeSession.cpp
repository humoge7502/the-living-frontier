#include "LFTradeSession.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "LFPersistenceComponent.h"
#include "LivingFrontierCharacter.h"
#include "Misc/Guid.h"
#include "Net/UnrealNetwork.h"

namespace
{
	FString CharacterNameOf(const ALivingFrontierCharacter* Character)
	{
		if (!Character)
		{
			return FString();
		}
		const APlayerState* State = Character->GetPlayerState();
		return State ? State->GetPlayerName() : Character->GetName();
	}
}

ALFTradeSession::ALFTradeSession()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
}

void ALFTradeSession::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFTradeSession, bTradePending);
	DOREPLIFETIME(ALFTradeSession, bHasTrade);
	DOREPLIFETIME(ALFTradeSession, OffererName);
	DOREPLIFETIME(ALFTradeSession, PartnerName);
	DOREPLIFETIME(ALFTradeSession, GiveCredits);
	DOREPLIFETIME(ALFTradeSession, RequestCredits);
	DOREPLIFETIME(ALFTradeSession, TradeStatus);
	DOREPLIFETIME(ALFTradeSession, TradeMessage);
}

ALFTradeSession* ALFTradeSession::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ALFTradeSession> It(const_cast<UWorld*>(World)); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

ALivingFrontierCharacter* ALFTradeSession::FindNearbyCounterparty(const UWorld* World,
	const ALivingFrontierCharacter* Offerer, float MaxRangeCm)
{
	if (!World || !Offerer)
	{
		return nullptr;
	}

	ALivingFrontierCharacter* Best = nullptr;
	float BestDist = MaxRangeCm;
	for (TActorIterator<ALivingFrontierCharacter> It(const_cast<UWorld*>(World)); It; ++It)
	{
		ALivingFrontierCharacter* Candidate = *It;
		if (!Candidate || Candidate == Offerer || Candidate->GetActorLocation().Z <= -1000.f)
		{
			continue;
		}
		// Only a player whose backend session is ready can actually settle a trade; offering to
		// a disconnected or still-loading pawn would only fail later with a confusing error.
		ULFPersistenceComponent* Persistence = Candidate->GetPersistence();
		if (!Persistence || Persistence->GetState() != ELFPersistenceState::Ready || Persistence->GetAccountUserId().IsEmpty())
		{
			continue;
		}
		const float Dist = FVector::Dist(Candidate->GetActorLocation(), Offerer->GetActorLocation());
		if (Dist < BestDist)
		{
			BestDist = Dist;
			Best = Candidate;
		}
	}
	return Best;
}

void ALFTradeSession::SetMessage(const FString& Message)
{
	TradeMessage = Message;
	UE_LOG(LogTemp, Log, TEXT("LF Trade: %s"), *Message);
}

ULFPersistenceComponent* ALFTradeSession::GetPendingOfferer() const
{
	return OffererComponent.Get();
}

ULFPersistenceComponent* ALFTradeSession::GetPendingPartner() const
{
	return PartnerComponent.Get();
}

void ALFTradeSession::HandleOfferRequest(ULFPersistenceComponent* Requester, int32 InGiveCredits, int32 InRequestCredits,
	ALivingFrontierCharacter* ExplicitPartner)
{
	if (!HasAuthority() || !Requester || !GetWorld())
	{
		return;
	}

	if (bTradePending || bRequestInFlight)
	{
		SetMessage(TEXT("A trade is already in progress."));
		return;
	}
	if (InGiveCredits < 0 || InRequestCredits < 0 || (InGiveCredits == 0 && InRequestCredits == 0))
	{
		SetMessage(TEXT("Enter at least one non-zero amount."));
		return;
	}
	if (InGiveCredits > 1000000000 || InRequestCredits > 1000000000)
	{
		SetMessage(TEXT("That amount is too large."));
		return;
	}

	ALivingFrontierCharacter* Offerer = Cast<ALivingFrontierCharacter>(Requester->GetOwner());
	if (!Offerer)
	{
		return;
	}
	if (Requester->GetState() != ELFPersistenceState::Ready || Requester->GetAccountUserId().IsEmpty())
	{
		SetMessage(TEXT("You are not connected to the backend, so trading is unavailable."));
		return;
	}

	// ExplicitPartner names the counterparty directly (test harness only), when it is a ready
	// player other than the offerer. Otherwise use the production nearest-player rule.
	ALivingFrontierCharacter* Partner = nullptr;
	if (ExplicitPartner && ExplicitPartner != Offerer)
	{
		ULFPersistenceComponent* ExplicitPersistence = ExplicitPartner->GetPersistence();
		if (ExplicitPersistence && ExplicitPersistence->GetState() == ELFPersistenceState::Ready
			&& !ExplicitPersistence->GetAccountUserId().IsEmpty())
		{
			Partner = ExplicitPartner;
		}
	}
	if (!Partner)
	{
		Partner = FindNearbyCounterparty(GetWorld(), Offerer, 2500.f);
	}
	if (!Partner || !Partner->GetPersistence())
	{
		SetMessage(TEXT("No other connected player is close enough to trade with."));
		return;
	}
	ULFPersistenceComponent* PartnerComp = Partner->GetPersistence();

	const FString LocalOffererName = CharacterNameOf(Offerer);
	const FString LocalPartnerName = CharacterNameOf(Partner);
	const FString NewTradeId = FString::Printf(TEXT("trade_%s"),
		*FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(24));

	TradeId = NewTradeId;
	OffererUserId = Requester->GetAccountUserId();
	OffererComponent = Requester;
	PartnerComponent = PartnerComp;

	this->OffererName = LocalOffererName;
	this->PartnerName = LocalPartnerName;
	this->GiveCredits = InGiveCredits;
	this->RequestCredits = InRequestCredits;
	TradeStatus = FString();
	bRequestInFlight = true;
	SetMessage(TEXT("Sending offer..."));

	// Flush both parties' pending autosaves first (FlushSavesThen): the backend escrows the
	// offer against the STORED documents, and the post-trade reload replaces the local copies -
	// recent in-memory gains must be stored before the trade or they would be lost.
	TWeakObjectPtr<ALFTradeSession> WeakThis(this);
	TWeakObjectPtr<ULFPersistenceComponent> WeakOfferer = Requester;
	TWeakObjectPtr<ULFPersistenceComponent> WeakPartner = PartnerComp;
	TSharedPtr<int32> PendingFlushes = MakeShared<int32>(2);
	auto SendOffer = [WeakThis, WeakOfferer, WeakPartner, PendingFlushes, NewTradeId, InGiveCredits, InRequestCredits, LocalPartnerName]()
	{
		if (--(*PendingFlushes) > 0)
		{
			return;
		}
		ALFTradeSession* Self = WeakThis.Get();
		ULFPersistenceComponent* OffererPersistence = WeakOfferer.Get();
		ULFPersistenceComponent* PartnerPersistence = WeakPartner.Get();
		if (!Self || !OffererPersistence || !PartnerPersistence)
		{
			return;
		}
		OffererPersistence->TradeOffer(NewTradeId, PartnerPersistence->GetAccountUserId(),
			ULFPersistenceComponent::MakeCharacterId(LocalPartnerName), InGiveCredits, InRequestCredits,
			[WeakThis](bool bOk, const FString& Message)
			{
				ALFTradeSession* Reply = WeakThis.Get();
				if (!Reply)
				{
					return;
				}
				Reply->bRequestInFlight = false;
				if (bOk)
				{
					Reply->bTradePending = true;
					Reply->bHasTrade = true;
					Reply->TradeStatus = TEXT("pending");
					Reply->SetMessage(FString::Printf(TEXT("Offer sent to %s.%s"),
						*Reply->PartnerName,
						Reply->GiveCredits > 0 || Reply->RequestCredits > 0
							? *FString::Printf(TEXT(" Give %d, request %d."), Reply->GiveCredits, Reply->RequestCredits)
							: TEXT("")));
					// The backend escrowed the offered credits/items immediately. Re-read the
					// offerer's stored document now so the local balance and inventory (and the
					// economy revision) match the escrow; otherwise a debounced autosave from the
					// pre-offer snapshot would be stale (it is now refused as economy_conflict).
					if (ULFPersistenceComponent* OffererComp = Reply->OffererComponent.Get())
					{
						OffererComp->ReloadAfterTrade();
					}
				}
				else
				{
					Reply->SetMessage(FString::Printf(TEXT("Offer failed: %s"), *Message));
				}
			});
	};
	Requester->FlushSavesThen(SendOffer);
	PartnerComp->FlushSavesThen(SendOffer);
}

void ALFTradeSession::HandleAcceptRequest(ULFPersistenceComponent* Requester)
{
	if (!HasAuthority() || !Requester)
	{
		return;
	}
	if (!bTradePending)
	{
		SetMessage(TEXT("There is no pending offer to accept."));
		return;
	}
	if (!PartnerComponent.IsValid() || Requester != PartnerComponent.Get())
	{
		SetMessage(TEXT("Only the named trading partner can accept this offer."));
		return;
	}

	TWeakObjectPtr<ALFTradeSession> WeakThis(this);
	const FString LocalTradeId = TradeId;
	const FString LocalOffererUserId = OffererUserId;
	// Flush both parties' pending autosaves before the backend settles the trade; the post-trade
	// reload replaces both local copies with the stored documents.
	TWeakObjectPtr<ULFPersistenceComponent> WeakRequester = Requester;
	TWeakObjectPtr<ULFPersistenceComponent> WeakOfferer = OffererComponent;
	TArray<TWeakObjectPtr<ULFPersistenceComponent>> Parties;
	Parties.Add(WeakRequester);
	if (WeakOfferer.IsValid())
	{
		Parties.Add(WeakOfferer);
	}
	TSharedPtr<int32> PendingFlushes = MakeShared<int32>(Parties.Num());
	auto SendAccept = [WeakThis, WeakRequester, LocalTradeId, LocalOffererUserId, PendingFlushes]()
	{
		if (--(*PendingFlushes) > 0)
		{
			return;
		}
		ALFTradeSession* Self = WeakThis.Get();
		ULFPersistenceComponent* RequesterPersistence = WeakRequester.Get();
		if (!Self || !RequesterPersistence)
		{
			return;
		}
		RequesterPersistence->TradeAccept(LocalTradeId, LocalOffererUserId,
			[WeakThis](bool bOk, const FString& Message)
			{
				ALFTradeSession* Reply = WeakThis.Get();
				if (!Reply)
				{
					return;
				}
				if (!bOk)
				{
					// Pending stays true: the counterparty may still acquire the credits and accept,
					// or either side may cancel.
					Reply->SetMessage(FString::Printf(TEXT("Accept failed: %s"), *Message));
					return;
				}
				Reply->bTradePending = false;
				Reply->TradeStatus = TEXT("accepted");
				Reply->SetMessage(FString::Printf(TEXT("Trade accepted: %s gave %d, received %d."),
					*Reply->OffererName, Reply->GiveCredits, Reply->RequestCredits));

				// The backend has changed both stored characters. Replace both local copies so a
				// later save cannot push pre-trade credits back over the traded values.
				if (ULFPersistenceComponent* A = Reply->OffererComponent.Get())
				{
					A->ReloadAfterTrade();
				}
				if (ULFPersistenceComponent* B = Reply->PartnerComponent.Get())
				{
					B->ReloadAfterTrade();
				}
			});
	};
	for (const TWeakObjectPtr<ULFPersistenceComponent>& Party : Parties)
	{
		if (ULFPersistenceComponent* P = Party.Get())
		{
			P->FlushSavesThen(SendAccept);
		}
	}
}

void ALFTradeSession::HandleCancelRequest(ULFPersistenceComponent* Requester)
{
	if (!HasAuthority() || !Requester)
	{
		return;
	}
	if (!bTradePending)
	{
		SetMessage(TEXT("There is no pending offer to cancel."));
		return;
	}
	if (Requester != OffererComponent.Get() && Requester != PartnerComponent.Get())
	{
		SetMessage(TEXT("Only a party to this trade can cancel it."));
		return;
	}

	TWeakObjectPtr<ALFTradeSession> WeakThis(this);
	// Cancel only returns the escrow; it is issued immediately (the harness chains the next wire
	// probe 2 s after the offer probe). The offer and accept paths flush pending saves first.
	Requester->TradeCancel(TradeId, OffererUserId,
		[WeakThis](bool bOk, const FString& Message)
		{
			ALFTradeSession* Self = WeakThis.Get();
			if (!Self)
			{
				return;
			}
			if (!bOk)
			{
				Self->SetMessage(FString::Printf(TEXT("Cancel failed: %s"), *Message));
				return;
			}
			Self->bTradePending = false;
			Self->TradeStatus = TEXT("cancelled");
			Self->SetMessage(TEXT("Offer cancelled; the escrow was returned to its owner."));

			// Escrow returned: re-read both characters so the local balances match the backend.
			if (ULFPersistenceComponent* A = Self->OffererComponent.Get())
			{
				A->ReloadAfterTrade();
			}
			if (ULFPersistenceComponent* B = Self->PartnerComponent.Get())
			{
				B->ReloadAfterTrade();
			}
		});
}
