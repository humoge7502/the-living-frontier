#include "LivingFrontierGameMode.h"

#include "LivingFrontierCharacter.h"

ALivingFrontierGameMode::ALivingFrontierGameMode()
{
	DefaultPawnClass = ALivingFrontierCharacter::StaticClass();
}
