#include "LivingFrontierGameMode.h"

#include "LFLandingHUD.h"
#include "LivingFrontierCharacter.h"

ALivingFrontierGameMode::ALivingFrontierGameMode()
{
	DefaultPawnClass = ALivingFrontierCharacter::StaticClass();
	HUDClass = ALFLandingHUD::StaticClass();
}
