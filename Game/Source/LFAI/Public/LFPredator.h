#pragma once

#include "CoreMinimal.h"
#include "LFCreature.h"
#include "LFPredator.generated.h"

/** Ambush predator: patrols, chases the player in sense range, lunges on contact (knockback). */
UCLASS()
class LFAI_API ALFPredator : public ALFCreature
{
	GENERATED_BODY()

public:
	ALFPredator();
};
