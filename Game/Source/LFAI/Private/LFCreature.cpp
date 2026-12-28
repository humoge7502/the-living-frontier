#include "LFCreature.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "LFGrazer.h"
#include "LFPlayerController.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LFAI.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ALFCreature::ALFCreature()
{
	PrimaryActorTick.bCanEverTick = true;

	// Phase 2: server-simulated creatures with replicated movement.
	// Direct flag assignment — SetReplicates() on the CDO warns at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(true);

	GetCapsuleComponent()->InitCapsuleSize(55.f, 70.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(RootComponent);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(RootComponent);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 360.f, 0.f);
	Movement->MaxWalkSpeed = WanderSpeed;
	// Creatures are spawned without a controller, and CharacterMovement aborts simulation when
	// there is no controller unless this flag is set (PerformMovement returns early at
	// CharacterMovementComponent.cpp:5563/5587). Without it every wander/flee/chase decision
	// above was computed but the creature never moved at all - observed 2026-12-27: the
	// predator entered Chase and stayed there for the whole run without closing on its target.
	Movement->bRunPhysicsWithNoController = true;
}

void ALFCreature::BeginPlay()
{
	Super::BeginPlay();

	// Species art is chosen here rather than in the constructor so subclasses only have to
	// set a mesh path: the base class owns the loading and the collision/pivot fix-ups.
	if (SpeciesMeshPath != NAME_None)
	{
		if (UStaticMesh* SpeciesMesh = LoadObject<UStaticMesh>(nullptr, *SpeciesMeshPath.ToString()))
		{
			BodyMesh->SetStaticMesh(SpeciesMesh);
			// The generated meshes are authored with the origin at the feet, so aligning the
			// pivot to the capsule base makes them stand on the ground instead of sinking.
			BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			// HeadMesh is a Phase 1 placeholder part; the authored species mesh has its own head.
			HeadMesh->SetVisibility(false);
		}
		else
		{
			UE_LOG(LogLFAI, Warning, TEXT("%s: could not load species mesh '%s'; keeping primitive."),
				*GetClass()->GetName(), *SpeciesMeshPath.ToString());
		}
	}

	HomeLocation = GetActorLocation();
	MoveTarget = HomeLocation;
	UE_LOG(LogLFAI, Display, TEXT("%s spawned at %s"), *GetClass()->GetName(), *HomeLocation.ToString());
}

void ALFCreature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Clients receive replicated movement; only the server simulates behaviour.
	if (!HasAuthority())
	{
		return;
	}
	DecideState(DeltaSeconds);
}

void ALFCreature::DecideState(float DeltaSeconds)
{
	if (bPredated)
	{
		return;
	}

	StateTimer += DeltaSeconds;
	DecisionTimer -= DeltaSeconds;
	LungeCooldown = FMath::Max(0.f, LungeCooldown - DeltaSeconds);

	// Creatures used to react only to GetFirstPlayerController()'s pawn, which on a listen server
	// is always the host: remote clients were invisible to the wildlife. Target the nearest player.
	float DistToPlayer = TNumericLimits<float>::Max();
	APawn* PlayerPawn = FindNearestPlayerPawn(DistToPlayer);

	if (DecisionTimer > 0.f)
	{
		if (State == ECreatureState::Wander || State == ECreatureState::Chase || State == ECreatureState::Flee)
		{
			const float Speed = State == ECreatureState::Chase ? ChaseSpeed : (State == ECreatureState::Flee ? FleeSpeed : WanderSpeed);
			SteerToward(MoveTarget, Speed);
		}
		return;
	}
	DecisionTimer = 0.4f;
	const ECreatureState Before = State;

	if (bIsPredator)
	{
		if (PlayerPawn && DistToPlayer < SenseRadiusCm)
		{
			State = ECreatureState::Chase;
			MoveTarget = PlayerPawn->GetActorLocation();
			if (DistToPlayer < 160.f && LungeCooldown <= 0.f)
			{
				LungeCooldown = 3.f;
				FVector Dir = (PlayerPawn->GetActorLocation() - GetActorLocation());
				Dir.Normalize();
				if (ACharacter* PlayerCharacter = Cast<ACharacter>(PlayerPawn))
				{
					PlayerCharacter->LaunchCharacter(Dir * 900.f + FVector(0.f, 0.f, 420.f), true, true);
					// Server-authoritative damage: the lunge is a real attack, not just a shove.
					// TakeDamage() is a no-op on clients, so this cannot be triggered remotely.
					PlayerCharacter->TakeDamage(12.f, FDamageEvent(), nullptr, this);
				}
				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red, TEXT("Predator lunge!"));
				}
			}
		}
		else
		{
			// No player in reach: hunt the nearest grazer. A predator with nothing to hunt is
			// not an ecosystem; this also gives the grazer flee behaviour a second trigger.
			ALFGrazer* Prey = FindNearestPrey(PreySenseRadiusCm);
			if (Prey)
			{
				const float DistToPrey = FVector::Dist(GetActorLocation(), Prey->GetActorLocation());
				State = ECreatureState::Chase;
				MoveTarget = Prey->GetActorLocation();
				if (DistToPrey < 170.f && LungeCooldown <= 0.f)
				{
					LungeCooldown = 4.f;
					Prey->HandlePredated();
				}
			}
			else if (State == ECreatureState::Chase || StateTimer > 6.f)
			{
				State = ECreatureState::Wander;
				StateTimer = 0.f;
				MoveTarget = HomeLocation + FVector(FMath::RandRange(-HomeRadiusCm, HomeRadiusCm), FMath::RandRange(-HomeRadiusCm, HomeRadiusCm), 0.f);
			}
		}
	}
	else
	{
		// Grazers flee a nearby predator first (the nearer danger), then a player.
		ALFCreature* Predator = FindNearestPredator(PreyFleeRadiusCm);
		if (Predator)
		{
			State = ECreatureState::Flee;
			FVector Away = GetActorLocation() - Predator->GetActorLocation();
			Away.Normalize();
			MoveTarget = GetActorLocation() + Away * 1500.f;
		}
		else if (PlayerPawn && DistToPlayer < SenseRadiusCm)
		{
			State = ECreatureState::Flee;
			FVector Away = GetActorLocation() - PlayerPawn->GetActorLocation();
			Away.Normalize();
			MoveTarget = GetActorLocation() + Away * 1500.f;
		}
		else if (State == ECreatureState::Flee || StateTimer > FMath::RandRange(3.f, 6.f))
		{
			State = (StateTimer > 9.f) ? ECreatureState::Idle : ECreatureState::Wander;
			if (State == ECreatureState::Wander && FVector::Dist(GetActorLocation(), MoveTarget) < 200.f)
			{
				MoveTarget = HomeLocation + FVector(FMath::RandRange(-HomeRadiusCm, HomeRadiusCm), FMath::RandRange(-HomeRadiusCm, HomeRadiusCm), 0.f);
				StateTimer = 0.f;
			}
		}
	}

	if (State != Before)
	{
		// Transition log: the only way to see ecology behaviour in a headless harness run.
		UE_LOG(LogLFAI, Log, TEXT("LF Ecology: %s %s -> %s (nearest player %s)"),
			*GetName(), StateName(Before), StateName(State),
			PlayerPawn ? *PlayerPawn->GetName() : TEXT("none"));
	}
}

APawn* ALFCreature::FindNearestPlayerPawn(float& OutDistance) const
{
	APawn* Best = nullptr;
	float BestSq = TNumericLimits<float>::Max();
	if (UWorld* World = GetWorld())
	{
		const FVector Here = GetActorLocation();
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			APawn* Candidate = PC ? PC->GetPawn() : nullptr;
			if (!Candidate)
			{
				continue;
			}
			// A player reading the front-end menu (standalone launch) has not entered the world yet.
			// The menu overlays a live world, so without this the wildlife could wound or kill the
			// player while they are still signing in or choosing a pilot (observed: health 100 -> 16
			// in one minute with the menu open). Such a player is not a valid target.
			if (const ALFPlayerController* LFPC = Cast<ALFPlayerController>(PC))
			{
				if (LFPC->IsMainMenuOpen())
				{
					continue;
				}
			}
			const float Sq = FVector::DistSquared(Here, Candidate->GetActorLocation());
			if (Sq < BestSq)
			{
				BestSq = Sq;
				Best = Candidate;
			}
		}
	}
	OutDistance = Best ? FMath::Sqrt(BestSq) : TNumericLimits<float>::Max();
	return Best;
}

ALFCreature* ALFCreature::FindNearestPredator(float MaxDist) const
{
	ALFCreature* Best = nullptr;
	float BestSq = MaxDist * MaxDist;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFCreature> It(World); It; ++It)
		{
			ALFCreature* Other = *It;
			if (!Other || Other == this || !Other->bIsPredator || Other->bPredated)
			{
				continue;
			}
			const float Sq = FVector::DistSquared(GetActorLocation(), Other->GetActorLocation());
			if (Sq < BestSq)
			{
				BestSq = Sq;
				Best = Other;
			}
		}
	}
	return Best;
}

ALFGrazer* ALFCreature::FindNearestPrey(float MaxDist) const
{
	ALFGrazer* Best = nullptr;
	float BestSq = MaxDist * MaxDist;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFGrazer> It(World); It; ++It)
		{
			ALFGrazer* Other = *It;
			if (!Other || Other->IsPredated())
			{
				continue;
			}
			const float Sq = FVector::DistSquared(GetActorLocation(), Other->GetActorLocation());
			if (Sq < BestSq)
			{
				BestSq = Sq;
				Best = Other;
			}
		}
	}
	return Best;
}

void ALFCreature::HandlePredated()
{
	if (!HasAuthority() || bPredated || bIsPredator)
	{
		return;
	}
	bPredated = true;
	State = ECreatureState::Idle;
	StateTimer = 0.f;
	DecisionTimer = 0.f;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	UE_LOG(LogLFAI, Log, TEXT("LF Ecology: %s was caught by a predator at %s; respawning in %.0fs."),
		*GetName(), *GetActorLocation().ToCompactString(), PredationRespawnSeconds);
	GetWorldTimerManager().SetTimer(PredationRespawnTimer, this, &ALFCreature::RespawnAfterPredation,
		PredationRespawnSeconds, false);
}

void ALFCreature::RespawnAfterPredation()
{
	if (!HasAuthority() || !bPredated)
	{
		return;
	}
	bPredated = false;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorLocation(HomeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
	State = ECreatureState::Idle;
	StateTimer = 0.f;
	MoveTarget = HomeLocation;
	UE_LOG(LogLFAI, Log, TEXT("LF Ecology: %s respawned at %s after predation."),
		*GetName(), *HomeLocation.ToCompactString());
}

const TCHAR* ALFCreature::StateName(ECreatureState InState)
{
	switch (InState)
	{
	case ECreatureState::Idle: return TEXT("Idle");
	case ECreatureState::Wander: return TEXT("Wander");
	case ECreatureState::Flee: return TEXT("Flee");
	case ECreatureState::Chase: return TEXT("Chase");
	default: return TEXT("?");
	}
}

void ALFCreature::SteerToward(const FVector& Target, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	FVector Dir = Target - GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero())
	{
		Dir.Normalize();
		AddMovementInput(Dir, 1.f);
	}
}
