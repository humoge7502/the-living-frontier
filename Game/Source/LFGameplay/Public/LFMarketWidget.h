#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFMarketWidget.generated.h"

class UBorder;
class UButton;
class UEditableTextBox;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Frontier Exchange panel (all-C++ UMG, opened with P).
 *
 * The market lives on the Nakama backend (lf_market_list / browse / buy / cancel / my_listings,
 * T-181): listings escrow the stack out of the seller's character at list time, a buy settles
 * buyer + seller in one transaction, and the economyRevision guard refuses stale saves. This
 * panel is a thin client: every request goes through ALFPlayerController::ServerBackendRpc (the
 * server overwrites the acting character/account ids and reloads the character after a settled
 * mutation) and the panel renders only what the backend answers.
 */
UCLASS()
class LFGAMEPLAY_API ULFMarketWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

	/** One listing row the panel can act on (a browse hit or one of the player's own listings). */
	struct FListing
	{
		FString ListingId;
		FString SellerUserId;
		FString ItemId;
		int32 Count = 0;
		int32 Price = 0;
		FString Status;
	};

	/** "lst_<12 hex>" - matches the backend's [A-Za-z0-9_-]{1,40} listing id rule. */
	static FString MakeListingId(const FString& GuidDigits);

	/** Parses one integer in [Min, Max]; returns -1 when the text is not a valid integer in range. */
	static int32 ParseIntInRange(const FString& Raw, int32 Min, int32 Max);

	/** lf_market_browse reply -> numbered rows + listings. False (with OutMessage) on error. */
	static bool ParseBrowse(const FString& Json, TArray<FListing>& OutListings, FString& OutText, FString& OutMessage);

	/** lf_market_my_listings reply -> numbered rows with status + listings. */
	static bool ParseMyListings(const FString& Json, TArray<FListing>& OutListings, FString& OutText, FString& OutMessage);

	/** true when the reply has ok:true; otherwise OutMessage carries "error: message". */
	static bool ParseMarketReply(const FString& Json, bool bTransportOk, FString& OutMessage);

	/** Reads the number after `<Label> ` in the wallet line (e.g. "Ferrite Shard 2"); -1 if absent. */
	static int32 ParseWalletCount(const FString& WalletText, const FString& Label);

	/** JSON payload builders (proper JSON serialisation, so text cannot break out). */
	static FString BuildListPayload(const FString& ListingId, const FString& CharacterId, const FString& ItemId, int32 Count, int32 Price);
	static FString BuildBuyPayload(const FString& ListingId, const FString& SellerUserId, const FString& BuyerCharacterId);
	static FString BuildCancelPayload(const FString& ListingId, const FString& SellerUserId);

	/** Test hook (client probe): fills the form fields and runs the matching button handler. */
	void ProbeRunAction(const FString& Action, const FString& Arg1, const FString& Arg2, const FString& Arg3);

	/** Test hooks: current status / browse / my-listings / wallet text. */
	FString ProbeGetStatus() const;
	FString ProbeGetBrowseText() const;
	FString ProbeGetMyListingsText() const;
	FString ProbeGetWalletText() const;

	/**
	 * Test hook (headless probe): UMG widgets do not tick under -nullrhi, so the probe pumps the
	 * backend reply inbox and the wallet line itself; in a rendered session NativeTick does both.
	 */
	void ProbePumpReplies();

private:
	UFUNCTION() void OnListClicked();
	UFUNCTION() void OnBuyClicked();
	UFUNCTION() void OnCancelClicked();
	UFUNCTION() void OnRefreshClicked();
	UFUNCTION() void OnCloseClicked();

	void RefreshAll();
	void SendMarketRpc(const FString& RpcId, const FString& Payload, const FString& Kind);
	void DispatchReplies();
	void HandleReply(const FString& Kind, bool bTransportOk, const FString& Json);
	void SetStatus(const FString& Text);
	void UpdateWallet();
	FString GetLocalCharacterId() const;

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UTextBlock> WalletText;
	UPROPERTY() TObjectPtr<UTextBlock> BrowseText;
	UPROPERTY() TObjectPtr<UTextBlock> MyListingsText;
	UPROPERTY() TObjectPtr<UEditableTextBox> ItemInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> CountInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> PriceInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> BuyIndexInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> CancelIndexInput;

	TArray<FListing> BrowseListings;
	TArray<FListing> MyListings;
	/** Request id -> what the reply is for ("browse", "mine", "list", "buy", "cancel"). */
	TMap<int32, FString> PendingKinds;
	int32 NextRequestId = 0;
	double LastRefreshTime = -1000.0;
	bool bPanelOpen = false;
	bool bMutationInFlight = false;
};
