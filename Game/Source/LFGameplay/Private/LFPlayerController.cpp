#include "LFPlayerController.h"

#include "Components/InputComponent.h"
#include "InputCoreTypes.h"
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
