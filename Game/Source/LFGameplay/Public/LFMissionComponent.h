#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LFMissionComponent.generated.h"

class ALivingFrontierCharacter;

/**
 * One authored mission: a prerequisite chain, an objective the authoritative character state can
 * answer, and a one-time reward. Objectives are derived from server-owned, replicated progress
 * (surveyed sites, structures built, progression level), so a client cannot claim completion.
 */
struct FLFMissionDef
{
	FString Id;
	FString Title;
	FString Objective;
	FString PrerequisiteId;
	int32 RewardCredits = 0;
	int32 RewardXp = 0;
	TFunction<bool(const ALivingFrontierCharacter*)> IsComplete;
};

/**
 * Server-side mission tracker for one ALivingFrontierCharacter.
 *
 * Every tick (0.5 s) it looks at the character's authoritative state and completes the next
 * eligible mission whose objective is met: the id is added to the replicated completed list,
 * the credit and XP rewards are granted once (the id guard stops a replay), and persistence is
 * marked dirty so the completed list is saved with the character document. Completed ids are
 * restored from the backend document by ULFPersistenceComponent on load.
 */
UCLASS(ClassGroup = (LivingFrontier), meta = (BlueprintSpawnableComponent))
class LFGAMEPLAY_API ULFMissionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULFMissionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The authored mission chain, in order. */
	static const TArray<FLFMissionDef>& GetMissionDefs();

	/** Evaluates the chain once (public so tests and UI probes can force a pass). Server-only. */
	void EvaluateNow();

	/** Last evaluation result, for logs/tests: number of missions completed in this call. */
	int32 GetLastCompletedCount() const { return LastCompletedCount; }

private:
	ALivingFrontierCharacter* GetCharacter() const;

	int32 LastCompletedCount = 0;
};
