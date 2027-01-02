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

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Creature vocalisations (T-157). The server bumps VoiceSerial and sets VoiceKind each time a
	 * grazer starts to flee (1) or a predator starts a chase (2); every client plays the local
	 * sound once on the change (OnRep_VoiceSerial). Presentation only - the behaviour state itself
	 * stays server-side.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_VoiceSerial)
	int32 VoiceSerial = 0;

	UPROPERTY(Replicated)
	uint8 VoiceKind = 0;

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
	/**
	 * Server-side behaviour states. Movement still replicates; the state itself is simulation
	 * detail and is logged on every transition ("LF Ecology: ... Before -> After").
	 * Feed = grazing at a spot (grazer) or feeding on a kill (predator);
	 * Sleep = resting until the dwell timer expires, woken early by a nearby threat;
	 * Regroup = a grazer walking back toward a herd-mate after a flee (herd cohesion).
	 */
	enum class ECreatureState { Idle, Wander, Flee, Chase, Feed, Sleep, Regroup };

	void DecideState(float DeltaSeconds);
	void SteerToward(const FVector& Target, float Speed);
	/** Changes state, resets the state timer and rolls the dwell time for Feed/Sleep. */
	void EnterState(ECreatureState NewState);
	/** A random point inside the creature's home range (used for wander legs). */
	FVector RandomHomePoint() const;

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

	/** Mean seconds spent in Feed (grazing at a spot / feeding on a kill); +/-25% per entry. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float FeedSeconds = 7.f;

	/** Mean seconds spent in Sleep before resuming the wander cycle; +/-25% per entry. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float SleepSeconds = 10.f;

	/** Longest a single wander leg may last before the creature stops to feed or sleep. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float MaxWanderSeconds = 12.f;

	/**
	 * Grazers only: radius within which a grazer that first sees a threat alarms its herd-mates,
	 * so they flee even before the threat enters their own sense radius. 0 disables the alarm.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float HerdAlarmRadiusCm = 1400.f;

	/** Seconds a herd alarm keeps a grazer fleeing from the reported threat location. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float HerdAlarmSeconds = 4.f;

	/** Called on a grazer that hears the alarm: starts fleeing the reported threat location. */
	void ReceiveHerdAlarm(const FVector& ThreatLocation);

	/** Raises the alarm on every other living grazer within HerdAlarmRadiusCm. Returns how many. */
	int32 AlarmNearbyGrazers(const FVector& ThreatLocation);

	/**
	 * Grazers only: after a flee ends, a grazer with a living herd-mate within this radius walks
	 * toward it (Regroup) for up to RegroupSeconds or until RegroupArriveRadiusCm away.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float RegroupRadiusCm = 2600.f;

	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float RegroupSeconds = 6.f;

	/** Horizontal distance at which a regrouping grazer has rejoined its herd-mate. */
	UPROPERTY(EditDefaultsOnly, Category = "LF|Creature")
	float RegroupArriveRadiusCm = 450.f;

	/** Nearest other living grazer within MaxDist (the regroup anchor), or null. */
	ALFGrazer* FindHerdMate(float MaxDist) const;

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
	/** Dwell time rolled when entering Feed or Sleep (0 in other states). */
	float StateDuration = 0.f;
	/** Remaining seconds of a herd alarm (grazer) and the threat location it reported. */
	float HerdAlarmTimer = 0.f;
	FVector HerdThreatLocation = FVector::ZeroVector;

	/** Client (and host) side: plays the voice that VoiceSerial changed to. */
	UFUNCTION()
	void OnRep_VoiceSerial();

	/** Server-only: throttled (2 s per creature) voice event; bumps the replicated serial. */
	void Vocalize(uint8 Kind);

	/** Plays the voice for Kind near the local player with a manual distance falloff. */
	void PlayVoiceLocally(uint8 Kind);

	UPROPERTY()
	TObjectPtr<class USoundBase> GrazerVoiceSound;

	UPROPERTY()
	TObjectPtr<class USoundBase> PredatorVoiceSound;

	/** World time of the last vocalisation (server throttle). */
	double LastVoiceTime = -100.0;

	float CreatureBaseZ = -70.f;
	float CreatureAnimPhase = 0.f;
	float LastCreatureYaw = 0.f;
	float SmoothedCreatureBank = 0.f;
};
