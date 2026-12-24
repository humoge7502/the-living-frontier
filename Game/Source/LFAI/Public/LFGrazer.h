#pragma once

#include "CoreMinimal.h"
#include "LFCreature.h"
#include "LFGrazer.generated.h"

/** Passive herbivore: wanders/grazes its home range, flees the player up close. */
UCLASS()
class LFAI_API ALFGrazer : public ALFCreature
{
	GENERATED_BODY()

public:
	ALFGrazer();
};
