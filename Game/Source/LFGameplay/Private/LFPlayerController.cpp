#include "LFPlayerController.h"

#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "LFChatWidget.h"
#include "LFInventoryWidget.h"
#include "LFMapWidget.h"
#include "LFMainMenuWidget.h"
#include "LFSettingsWidget.h"
#include "LFTradeWidget.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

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

void ALFPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindAction(TEXT("Trade"), IE_Pressed, this, &ALFPlayerController::ToggleTrade);
		InputComponent->BindAction(TEXT("Chat"), IE_Pressed, this, &ALFPlayerController::ToggleChat);
		InputComponent->BindAction(TEXT("ChatEscape"), IE_Pressed, this, &ALFPlayerController::HandleEscape);
		// Inventory has no Input.ini mapping; bind the key directly so the panel also works in the
		// cooked run (a config-driven remappable action can replace this later).
		InputComponent->BindKey(EKeys::I, IE_Pressed, this, &ALFPlayerController::ToggleInventory);
		InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ALFPlayerController::ToggleMap);
	}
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
	if (!IsLocalController())
	{
		return;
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
	OpenChat();
}

void ALFPlayerController::OpenChat()
{
	if (!IsLocalController())
	{
		return;
	}

	if (!ChatWidget)
	{
		ChatWidget = CreateWidget<ULFChatWidget>(this, ULFChatWidget::StaticClass());
		if (ChatWidget)
		{
			ChatWidget->AddToViewport(15);
		}
	}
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

void ALFPlayerController::CloseChat()
{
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
	OpenSettings();
}

void ALFPlayerController::OpenSettings()
{
	if (!IsLocalController())
	{
		return;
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
	OpenInventory();
}

void ALFPlayerController::OpenInventory()
{
	if (!IsLocalController())
	{
		return;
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
	OpenMap();
}

void ALFPlayerController::OpenMap()
{
	if (!IsLocalController())
	{
		return;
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
