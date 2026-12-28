#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LFPlayerController.generated.h"

class ULFTradeWidget;
class ULFChatWidget;
class ULFSettingsWidget;
class ULFMainMenuWidget;
class ULFInventoryWidget;
class ULFMapWidget;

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

private:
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
};
