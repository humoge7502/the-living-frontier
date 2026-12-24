#include "LFLandingHUD.h"

#include "Blueprint/UserWidget.h"
#include "LFGameHUDWidget.h"

void ALFLandingHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	if (PC)
	{
		HUDWidget = CreateWidget<ULFGameHUDWidget>(PC);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport(10);
		}
	}
}
