#include "LFCreature.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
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
	StateTimer += DeltaSeconds;
	DecisionTimer -= DeltaSeconds;
	LungeCooldown = FMath::Max(0.f, LungeCooldown - DeltaSeconds);

	APawn* PlayerPawn = nullptr; // null-safe: headless runs may have no player/session
	if (GetWorld())
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			PlayerPawn = PC->GetPawn();
		}
	}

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

	const float DistToPlayer = PlayerPawn ? FVector::Dist(GetActorLocation(), PlayerPawn->GetActorLocation()) : TNumericLimits<float>::Max();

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
		else if (DistToPlayer > SenseRadiusCm * 2.2f || !PlayerPawn)
		{
			if (State == ECreatureState::Chase || StateTimer > 6.f)
			{
				State = ECreatureState::Wander;
				StateTimer = 0.f;
				MoveTarget = HomeLocation + FVector(FMath::RandRange(-HomeRadiusCm, HomeRadiusCm), FMath::RandRange(-HomeRadiusCm, HomeRadiusCm), 0.f);
			}
		}
	}
	else
	{
		if (PlayerPawn && DistToPlayer < SenseRadiusCm)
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
