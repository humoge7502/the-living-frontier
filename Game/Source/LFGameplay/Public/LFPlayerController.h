#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "LFClientSettings.h"
#include "LFPlayerController.generated.h"

class ULFTradeWidget;
class ULFChatWidget;
class ULFSettingsWidget;
class ULFMainMenuWidget;
class ULFInventoryWidget;
class ULFMapWidget;
class ULFCraftingWidget;
class ULFSocialWidget;
class ULFCharacterSheetWidget;
class ULFSettlementWidget;
class ULFMissionWidget;
class ULFGuildWidget;
class ULFMarketWidget;

/**
 * Project player controller. Its only addition over APlayerController is the trading panel:
 * the Trade action (T) toggles a local-only UMG panel and switches to game+UI input so the
 * player can type amounts and click buttons. Gameplay verbs remain on the character.
 */
UCLASS()
class LFGAMEPLAY_API ALFPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALFPlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	/** Trade action handler: opens the panel, or closes it when already open. */
	void ToggleTrade();

	void OpenTrade();
	void CloseTrade();

	/** Chat action handler: opens the chat input, or closes it when already open. */
	void ToggleChat();

	void OpenChat();
	void CloseChat();

	/** Escape: closes chat/trade when open, otherwise opens (or closes) the settings panel. */
	void HandleEscape();

	void OpenSettings();
	void CloseSettings();

	/** True while the settings panel is open (used by the settings probe). */
	bool IsSettingsPanelOpen() const;

	/** Test hook: applies a graphics preset through the settings panel (T-039 probe). */
	void ProbeApplyQuality(int32 Level);

	/** Front-end overlay: shown on normal sessions, skipped for -lfautotest / -lfvisualqa. */
	void OpenMainMenu();
	void CloseMainMenu();
	bool IsMainMenuOpen() const;

	/** Inventory panel (I): opens or closes the local inventory / field-record reader. */
	void ToggleInventory();
	void OpenInventory();
	void CloseInventory();
	bool IsInventoryPanelOpen() const;

	/** Survey map panel (M): opens or closes the local map of charted sites. */
	void ToggleMap();
	void OpenMap();
	void CloseMap();
	bool IsMapPanelOpen() const;

	/** Crafting panel (C): opens or closes the local workbench recipe panel. */
	void ToggleCrafting();
	void OpenCrafting();
	void CloseCrafting();
	bool IsCraftingPanelOpen() const;

	/** Social / players panel (O): opens or closes the local presence list. */
	void ToggleSocial();
	void OpenSocial();
	void CloseSocial();
	bool IsSocialPanelOpen() const;

	/** Character / equipment sheet (K): opens or closes the local stats + equipment panel. */
	void ToggleCharacterSheet();
	void OpenCharacterSheet();
	void CloseCharacterSheet();
	bool IsCharacterSheetOpen() const;

	/** Settlement / structures panel (N): opens or closes the local structures overview. */
	void ToggleSettlement();
	void OpenSettlement();
	void CloseSettlement();
	bool IsSettlementPanelOpen() const;

	/** Frontier contracts / mission log panel (L): opens or closes the local mission panel. */
	void ToggleMission();
	void OpenMission();
	void CloseMission();
	bool IsMissionPanelOpen() const;

	/** Frontier Guilds panel (G): opens or closes the local guild panel. */
	void ToggleGuild();
	void OpenGuild();
	void CloseGuild();
	bool IsGuildPanelOpen() const;

	/** The guild panel widget (null before it is first opened). Used by the client probe. */
	ULFGuildWidget* GetGuildWidget() const;

	/** The market panel widget (null before it is first opened). Used by the client probe. */
	ULFMarketWidget* GetMarketWidget() const;

	/**
	 * Client -> server: runs one Frontier Guilds / Frontier Exchange backend RPC through this
	 * player's own Nakama session (the server-side persistence component) and answers with
	 * ClientBackendReply. The id allowlist (lf_guild_* + lf_market_*) is deliberate: without it
	 * this RPC would be an open proxy to every backend RPC. For the RPCs that name an acting
	 * character or account the server overwrites those fields with the caller's own ids.
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerBackendRpc(int32 InRequestId, const FString& InRpcId, const FString& InJsonPayload);

	/** Server -> owning client: the backend reply for a guild RPC (transport flag + raw JSON). */
	UFUNCTION(Client, Reliable)
	void ClientBackendReply(int32 InRequestId, bool bTransportOk, const FString& InJsonPayload);

	/** Client-side: takes the oldest unread guild RPC reply (false when none). */
	bool ConsumeBackendReply(int32& OutRequestId, bool& bOutTransportOk, FString& OutJson);

	/** Frontier Exchange panel (P): opens or closes the local player-market panel. */
	void ToggleMarket();
	void OpenMarket();
	void CloseMarket();
	bool IsMarketPanelOpen() const;

	/** HUD controls overlay (F1): toggles the full key reference on the local HUD widget. */
	void ToggleHudHelp();
	bool IsHudHelpOpen() const;

	/**
	 * Re-reads the panel shortcuts stored in [LFControls] (FLFClientSettings::GetPanelKey) and
	 * rebinds the local key bindings (inventory / map / crafting / social / character sheet /
	 * settlement / mission). Called after the settings panel changes a shortcut; removes only the
	 * panel key bindings it previously added, keeping the action bindings intact.
	 */
	void RebindPanelShortcutKeys();

	/**
	 * Account session handed from the signed-in front-end to the game server. The local
	 * controller reads ULFAccountSubsystem and provides the Nakama session token, the account id
	 * and the selected character to the server's copy of this controller. Server-authoritative
	 * persistence then joins that session instead of using the dev name bridge (KI-018).
	 * On the server these fields are only ever set by the RPC below (or directly on a listen
	 * host); they are never replicated to other clients.
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerProvideAccountSession(const FString& InToken, const FString& InUserId, const FString& InEmail,
		const FString& InCharacterId, const FString& InCharacterName);

	/**
	 * Server -> owning client: one private chat line. bOutgoing is true for the sender's own
	 * delivery copy and false for the recipient's incoming copy. These lines stay in the local
	 * chat panel only; the replicated public relay never sees them.
	 */
	UFUNCTION(Client, Reliable)
	void ClientPrivateMessage(const FString& OtherName, const FString& Text, bool bOutgoing);

	/** Server -> owning client: private-message failure or usage notice shown locally in chat. */
	UFUNCTION(Client, Reliable)
	void ClientPrivateNotice(const FString& Notice);

	/** True when this client's local private transcript already contains Fragment (server probe). */
	bool HasPrivateLineContaining(const FString& Fragment) const;

	bool HasAccountSession() const { return bHasAccountSession; }
	const FString& GetAccountSessionToken() const { return AccountSessionToken; }
	const FString& GetAccountUserId() const { return AccountUserId; }
	const FString& GetAccountEmail() const { return AccountEmail; }
	const FString& GetSelectedCharacterId() const { return SelectedAccountCharacterId; }
	const FString& GetSelectedCharacterName() const { return SelectedAccountCharacterName; }

	/** Re-sends the local account session (call after sign-in or character selection). */
	void RefreshAccountSession();

	/** Server-authoritative sign-out: reverts this pawn's persistence to the guest character. */
	void ClearAccountSession();

	/** Headless end-to-end account check, enabled only by -lfaccounttest=<email>:<password>. */
	void RunAccountSelfTest(const FString& Credentials);

private:
	/** Creates the chat panel on demand (including on a private message before chat is opened). */
	ULFChatWidget* EnsureChatWidget();

	/** Binds the seven panel toggle keys from FLFClientSettings and records them in BoundPanelKeys. */
	void BindPanelShortcutKeys();

	/** Keys currently bound by BindPanelShortcutKeys (so a rebind can remove exactly those). */
	TArray<FKey> BoundPanelKeys;

	/** Soft UI tick played when a panel opens or closes (S_UI), scaled by the local SFX volume. */
	void PlayUiSound();

	UPROPERTY()
	TObjectPtr<class USoundBase> UiClickSound;

	/** Sends the local subsystem's account session to the server (no-op without one). */
	void TryProvideAccountSession();
	void FinishAccountSelfTest();
	void AccountSelfTestSaveNow();
	void AccountSelfTestReport(const FString& Stage, bool bPass);
	void AccountSelfTestReportFinal();
	void AccountSelfTestQuit();

	UPROPERTY()
	TObjectPtr<ULFTradeWidget> TradeWidget;

	UPROPERTY()
	TObjectPtr<ULFChatWidget> ChatWidget;

	UPROPERTY()
	TObjectPtr<ULFSettingsWidget> SettingsWidget;

	UPROPERTY()
	TObjectPtr<ULFMainMenuWidget> MainMenuWidget;

	UPROPERTY()
	TObjectPtr<ULFInventoryWidget> InventoryWidget;

	UPROPERTY()
	TObjectPtr<ULFMapWidget> MapWidget;

	UPROPERTY()
	TObjectPtr<ULFCraftingWidget> CraftingWidget;

	UPROPERTY()
	TObjectPtr<ULFSocialWidget> SocialWidget;

	UPROPERTY()
	TObjectPtr<ULFCharacterSheetWidget> CharacterSheetWidget;

	UPROPERTY()
	TObjectPtr<ULFSettlementWidget> SettlementWidget;

	UPROPERTY()
	TObjectPtr<ULFMissionWidget> MissionWidget;

	UPROPERTY()
	TObjectPtr<ULFGuildWidget> GuildWidget;

	UPROPERTY()
	TObjectPtr<ULFMarketWidget> MarketWidget;

	/** One backend reply waiting for the guild panel's next tick (client-side inbox). */
	struct FLFBackendReply
	{
		int32 RequestId = 0;
		bool bTransportOk = false;
		FString Json;
	};
	TArray<FLFBackendReply> BackendReplyInbox;

	bool bHasAccountSession = false;
	FString AccountSessionToken;
	FString AccountUserId;
	FString AccountEmail;
	FString SelectedAccountCharacterId;
	FString SelectedAccountCharacterName;

	int32 AccountSessionSendAttempts = 0;
	FTimerHandle AccountSessionSendTimer;

	bool bAccountSelfTest = false;
	FString AccountSelfTestExpectedCharacterId;
	int32 AccountSelfTestStage = 0;
};
