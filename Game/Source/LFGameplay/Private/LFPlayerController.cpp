#include "LFPlayerController.h"

#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
#include "LFChatWidget.h"
#include "LFTradeWidget.h"

ALFPlayerController::ALFPlayerController()
{
	bShowMouseCursor = false;
}

void ALFPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (InputComponent)
	{
		InputComponent->BindAction(TEXT("Trade"), IE_Pressed, this, &ALFPlayerController::ToggleTrade);
		InputComponent->BindAction(TEXT("Chat"), IE_Pressed, this, &ALFPlayerController::ToggleChat);
		InputComponent->BindAction(TEXT("ChatEscape"), IE_Pressed, this, &ALFPlayerController::CloseChat);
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
