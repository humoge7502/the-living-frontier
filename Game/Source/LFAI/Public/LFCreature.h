#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LFCreature.generated.h"

class UStaticMeshComponent;
class ALFGrazer;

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

	/**
	 * Authored species mesh (e.g. /Game/Art/Meshes/SM_Grazer). Loaded in BeginPlay by the
	 * base class so a subclass only names its art. Empty keeps the Phase 1 primitive body.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	FName SpeciesMeshPath;

	UPROPERTY(VisibleAnywhere, Category = "LF|Creature")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "LF|Creature")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

private:
	enum class ECreatureState { Idle, Wander, Flee, Chase };

	void DecideState(float DeltaSeconds);
	void SteerToward(const FVector& Target, float Speed);

	/** Nearest player pawn — any controller, host or remote client (multiplayer-aware). */
	APawn* FindNearestPlayerPawn(float& OutDistance) const;
	/** Nearest living predator / grazer within MaxDist; never returns this. */
	ALFCreature* FindNearestPredator(float MaxDist) const;
	ALFGrazer* FindNearestPrey(float MaxDist) const;

	/** A predator caught a grazer: hide it, stop its movement, respawn at HomeLocation later. */
	void HandlePredated();
	void RespawnAfterPredation();
	bool IsPredated() const { return bPredated; }

	static const TCHAR* StateName(ECreatureState InState);

	/**
	 * Predator: how far it looks for a grazer. Grazer: how far it senses a predator.
	 * Default 6000 cm: the predator spawns at radius 7500-9000 and the nearest grazer is
	 * ~3500 cm away, so a shorter radius meant it could never find prey (measured 2026-12-27).
	 */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float PreySenseRadiusCm = 6000.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float PreyFleeRadiusCm = 900.f;

	/** How long a caught grazer stays hidden before it respawns at its home point. */
	static constexpr float PredationRespawnSeconds = 45.f;

	bool bPredated = false;
	FTimerHandle PredationRespawnTimer;

	ECreatureState State = ECreatureState::Idle;
	FVector HomeLocation = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;
	float StateTimer = 0.f;
	float DecisionTimer = 0.f;
	float LungeCooldown = 0.f;
};
