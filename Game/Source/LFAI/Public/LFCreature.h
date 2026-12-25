#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LFCreature.generated.h"

class UStaticMeshComponent;

/**
 * Phase 1 creature base: tick-driven simple behaviours (wander / flee / chase)
 * with readable speeds. Phase 2: the server runs the behaviour loop and movement
 * replicates to clients; clients never simulate AI (NETWORKING.md §4).
 * Subclasses configure body plan + tuning; the loop lives here.
 */
UCLASS()
class LFAI_API ALFCreature : public ACharacter
{
	GENERATED_BODY()

public:
	ALFCreature();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Species tuning, set by subclass constructors. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float WanderSpeed = 180.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float FleeSpeed = 520.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float ChaseSpeed = 620.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float HomeRadiusCm = 3000.f;

	/** Fear radius (grazer) or detection radius (predator). */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float SenseRadiusCm = 700.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	bool bIsPredator = false;

	UPROPERTY(VisibleAnywhere, Category = "LF|Creature")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Creature")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

private:
	enum class ECreatureState { Idle, Wander, Flee, Chase };

	void DecideState(float DeltaSeconds);
	void SteerToward(const FVector& Target, float Speed);

	ECreatureState State = ECreatureState::Idle;
	FVector HomeLocation = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;
	float StateTimer = 0.f;
	float DecisionTimer = 0.f;
	float LungeCooldown = 0.f;
};
