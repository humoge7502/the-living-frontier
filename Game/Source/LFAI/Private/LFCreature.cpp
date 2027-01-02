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
#include "Kismet/GameplayStatics.h"
#include "LFAI.h"
#include "LFClientSettings.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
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

void ALFCreature::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALFCreature, VoiceSerial);
	DOREPLIFETIME(ALFCreature, VoiceKind);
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
	CreatureBaseZ = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	LastCreatureYaw = GetActorRotation().Yaw;
	CreatureAnimPhase = FMath::Fmod(FMath::Abs(HomeLocation.X * 0.013f + HomeLocation.Y * 0.017f), 2.f * PI);
	UE_LOG(LogLFAI, Display, TEXT("%s spawned at %s"), *GetClass()->GetName(), *HomeLocation.ToString());

	// Creature voices (T-157): original synthesized sounds imported by Art/Source/import_audio.py.
	// Loaded by path so a missing asset degrades to silence rather than a cook-time warning.
	GrazerVoiceSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_GrazerCall.S_GrazerCall"));
	PredatorVoiceSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_PredatorGrowl.S_PredatorGrowl"));
}

void ALFCreature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (BodyMesh && !bPredated && GetNetMode() != NM_DedicatedServer && DeltaSeconds > 0.f)
	{
		const float Speed = GetVelocity().Size2D();
		const float RefSpeed = bIsPredator ? ChaseSpeed : FleeSpeed;
		const float MoveAlpha = FMath::Clamp(Speed / FMath::Max(RefSpeed, 1.f), 0.f, 1.f);
		const float CurrentYaw = GetActorRotation().Yaw;
		const float YawRate = FMath::FindDeltaAngleDegrees(LastCreatureYaw, CurrentYaw) / FMath::Max(DeltaSeconds, 0.001f);
		LastCreatureYaw = CurrentYaw;
		SmoothedCreatureBank = FMath::FInterpTo(SmoothedCreatureBank, FMath::Clamp(YawRate * (bIsPredator ? 0.045f : 0.025f), -12.f, 12.f) * MoveAlpha, DeltaSeconds, 8.f);

		const float Freq = bIsPredator ? FMath::Lerp(7.5f, 14.0f, MoveAlpha) : FMath::Lerp(4.8f, 9.5f, MoveAlpha);
		if (MoveAlpha > 0.04f)
		{
			CreatureAnimPhase += DeltaSeconds * Freq;
		}
		const float IdleBreath = FMath::Sin(GetWorld()->GetTimeSeconds() * (bIsPredator ? 2.6f : 1.7f) + CreatureAnimPhase);
		const float BobAmp = bIsPredator ? (4.0f + 7.5f * MoveAlpha) : (2.2f + 4.2f * MoveAlpha);
		const float BobZ = MoveAlpha > 0.04f ? FMath::Abs(FMath::Sin(CreatureAnimPhase)) * BobAmp : IdleBreath * 0.9f;
		const float SwayRoll = MoveAlpha > 0.04f ? FMath::Sin(CreatureAnimPhase) * (bIsPredator ? 3.8f : 2.6f) * MoveAlpha : IdleBreath * 0.6f;
		const float PitchLean = MoveAlpha > 0.04f ? -(bIsPredator ? 10.5f : 4.5f) * MoveAlpha : IdleBreath * 0.8f;
		const FVector CurLoc = BodyMesh->GetRelativeLocation();
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, FMath::FInterpTo(CurLoc.Z, CreatureBaseZ + BobZ, DeltaSeconds, 14.f)));
		BodyMesh->SetRelativeRotation(FMath::RInterpTo(BodyMesh->GetRelativeRotation(), FRotator(PitchLean, 0.f, SwayRoll + SmoothedCreatureBank), DeltaSeconds, 12.f));
	}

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
	HerdAlarmTimer = FMath::Max(0.f, HerdAlarmTimer - DeltaSeconds);

	// Creatures used to react only to GetFirstPlayerController()'s pawn, which on a listen server
	// is always the host: remote clients were invisible to the wildlife. Target the nearest player.
	float DistToPlayer = TNumericLimits<float>::Max();
	APawn* PlayerPawn = FindNearestPlayerPawn(DistToPlayer);
	const bool bPlayerNear = PlayerPawn && DistToPlayer < SenseRadiusCm;

	if (DecisionTimer > 0.f)
	{
		if (State == ECreatureState::Wander || State == ECreatureState::Chase || State == ECreatureState::Flee
			|| State == ECreatureState::Regroup)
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
		if (State == ECreatureState::Feed)
		{
			// Feeding on a kill: stay at the carcass for a few seconds and ignore other prey.
			if (StateTimer >= StateDuration)
			{
				EnterState(ECreatureState::Wander);
				MoveTarget = RandomHomePoint();
			}
		}
		else if (State == ECreatureState::Sleep)
		{
			if (StateTimer >= StateDuration)
			{
				EnterState(ECreatureState::Wander);
				MoveTarget = RandomHomePoint();
			}
			else if (bPlayerNear)
			{
				// A player walking up to a resting predator wakes it.
				EnterState(ECreatureState::Chase);
				MoveTarget = PlayerPawn->GetActorLocation();
			}
		}
		else if (bPlayerNear)
		{
			EnterState(ECreatureState::Chase);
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
				EnterState(ECreatureState::Chase);
				MoveTarget = Prey->GetActorLocation();
				if (DistToPrey < 170.f && LungeCooldown <= 0.f)
				{
					LungeCooldown = 4.f;
					Prey->HandlePredated();
					// Turn to the carcass and feed before moving on: a predator that kills and
					// immediately hunts again is a weapon, not an animal.
					EnterState(ECreatureState::Feed);
					MoveTarget = GetActorLocation();
				}
			}
			else if (State == ECreatureState::Wander &&
				(StateTimer > MaxWanderSeconds || FVector::Dist2D(GetActorLocation(), MoveTarget) < 200.f))
			{
				// Nothing to hunt and the patrol leg is done: lie down between hunts.
				EnterState(ECreatureState::Sleep);
				MoveTarget = GetActorLocation();
			}
			else if (State == ECreatureState::Chase || State == ECreatureState::Idle || StateTimer > 20.f)
			{
				EnterState(ECreatureState::Wander);
				MoveTarget = RandomHomePoint();
			}
		}
	}
	else
	{
		// Grazers flee a nearby predator first (the nearer danger), then a player, then a herd
		// alarm raised by a herd-mate that already saw the threat.
		ALFCreature* Predator = FindNearestPredator(PreyFleeRadiusCm);
		const bool bDirectThreat = Predator || bPlayerNear;
		if (bDirectThreat || HerdAlarmTimer > 0.f)
		{
			const FVector ThreatLocation = Predator ? Predator->GetActorLocation()
				: (bPlayerNear ? PlayerPawn->GetActorLocation() : HerdThreatLocation);
			if (bDirectThreat && State != ECreatureState::Flee)
			{
				// The first grazer to see the threat raises the alarm for the rest of the herd.
				HerdThreatLocation = ThreatLocation;
				HerdAlarmTimer = HerdAlarmSeconds;
				AlarmNearbyGrazers(ThreatLocation);
			}
			EnterState(ECreatureState::Flee);
			FVector Away = GetActorLocation() - ThreatLocation;
			Away.Z = 0.f;
			if (!Away.Normalize())
			{
				Away = FVector(1.f, 0.f, 0.f);
			}
			MoveTarget = GetActorLocation() + Away * 1500.f;
		}
		else if (State == ECreatureState::Flee)
		{
			// The threat is gone: walk back to a herd-mate if one is nearby (herd cohesion - an alarm
			// makes the herd scatter, this brings it together again), otherwise patrol the home range.
			if (ALFGrazer* Mate = FindHerdMate(RegroupRadiusCm))
			{
				EnterState(ECreatureState::Regroup);
				MoveTarget = Mate->GetActorLocation();
			}
			else
			{
				EnterState(ECreatureState::Wander);
				MoveTarget = RandomHomePoint();
			}
		}
		else if (State == ECreatureState::Regroup)
		{
			ALFGrazer* Mate = FindHerdMate(RegroupRadiusCm);
			const bool bArrived = Mate && FVector::Dist2D(GetActorLocation(), Mate->GetActorLocation()) <= RegroupArriveRadiusCm;
			if (!Mate || bArrived || StateTimer >= StateDuration)
			{
				// Rejoined (or waited long enough / the mate is gone): resume the normal cycle.
				EnterState(ECreatureState::Wander);
				MoveTarget = RandomHomePoint();
			}
			else
			{
				MoveTarget = Mate->GetActorLocation();
			}
		}
		else if (State == ECreatureState::Feed)
		{
			// Grazing done: rest.
			if (StateTimer >= StateDuration)
			{
				EnterState(ECreatureState::Sleep);
				MoveTarget = GetActorLocation();
			}
		}
		else if (State == ECreatureState::Sleep)
		{
			if (StateTimer >= StateDuration)
			{
				EnterState(ECreatureState::Wander);
				MoveTarget = RandomHomePoint();
			}
		}
		else if (State == ECreatureState::Wander &&
			(StateTimer > MaxWanderSeconds || FVector::Dist2D(GetActorLocation(), MoveTarget) < 200.f))
		{
			// Reached a grazing spot (or walked long enough): stop and feed.
			EnterState(ECreatureState::Feed);
			MoveTarget = GetActorLocation();
		}
		else if (State == ECreatureState::Idle && StateTimer > 2.f)
		{
			EnterState(ECreatureState::Wander);
			MoveTarget = RandomHomePoint();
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

void ALFCreature::ReceiveHerdAlarm(const FVector& ThreatLocation)
{
	if (bPredated || bIsPredator || State == ECreatureState::Flee)
	{
		return;
	}
	HerdThreatLocation = ThreatLocation;
	HerdAlarmTimer = HerdAlarmSeconds;
	UE_LOG(LogLFAI, Log, TEXT("LF Ecology: %s alerted by herd to threat at %s."),
		*GetName(), *ThreatLocation.ToCompactString());
}

int32 ALFCreature::AlarmNearbyGrazers(const FVector& ThreatLocation)
{
	int32 Alarmed = 0;
	if (!GetWorld() || HerdAlarmRadiusCm <= 0.f)
	{
		return 0;
	}
	for (TActorIterator<ALFGrazer> It(GetWorld()); It; ++It)
	{
		ALFGrazer* Other = *It;
		if (!Other || Other == this || Other->IsPredated())
		{
			continue;
		}
		if (FVector::DistSquared(GetActorLocation(), Other->GetActorLocation()) <= FMath::Square(HerdAlarmRadiusCm)
			&& Other->HerdAlarmTimer <= 0.f && Other->State != ECreatureState::Flee)
		{
			Other->ReceiveHerdAlarm(ThreatLocation);
			++Alarmed;
		}
	}
	return Alarmed;
}

void ALFCreature::EnterState(ECreatureState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	StateTimer = 0.f;
	StateDuration = 0.f;
	// Creature voice (T-157): grazers give a short call when they start to flee, predators a low
	// growl when they start a chase. Server-only trigger; the replicated VoiceSerial makes every
	// client play the voice locally (see Vocalize / OnRep_VoiceSerial).
	if (NewState == ECreatureState::Flee && !bIsPredator)
	{
		Vocalize(1);
	}
	else if (NewState == ECreatureState::Chase && bIsPredator)
	{
		Vocalize(2);
	}
	if (NewState == ECreatureState::Feed)
	{
		StateDuration = FMath::FRandRange(FeedSeconds * 0.75f, FeedSeconds * 1.25f);
	}
	else if (NewState == ECreatureState::Sleep)
	{
		StateDuration = FMath::FRandRange(SleepSeconds * 0.75f, SleepSeconds * 1.25f);
	}
	else if (NewState == ECreatureState::Regroup)
	{
		StateDuration = RegroupSeconds;
	}
}

void ALFCreature::Vocalize(uint8 Kind)
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastVoiceTime < 2.0)
	{
		return;
	}
	LastVoiceTime = Now;
	VoiceKind = Kind;
	++VoiceSerial;
	PlayVoiceLocally(Kind);
	UE_LOG(LogLFAI, Log, TEXT("LF Ecology: %s voice %d (serial %d)"), *GetName(), static_cast<int32>(Kind), VoiceSerial);
}

void ALFCreature::OnRep_VoiceSerial()
{
	PlayVoiceLocally(VoiceKind);
}

void ALFCreature::PlayVoiceLocally(uint8 Kind)
{
	const float Volume = FLFClientSettings::GetSfxVolume();
	if (Volume <= 0.f)
	{
		return;
	}
	USoundBase* Sound = (Kind == 2) ? PredatorVoiceSound.Get() : GrazerVoiceSound.Get();
	if (!Sound)
	{
		return;
	}
	// Manual distance falloff from the LOCAL player: full within 600 cm, fading to nothing at
	// 2600 cm. Keeps a distant herd quiet without needing an attenuation asset.
	const APawn* LocalPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!LocalPawn)
	{
		return;
	}
	const float Distance = FVector::Dist(LocalPawn->GetActorLocation(), GetActorLocation());
	const float Falloff = FMath::Clamp(1.f - (Distance - 600.f) / 2000.f, 0.f, 1.f);
	if (Falloff <= 0.02f)
	{
		return;
	}
	UGameplayStatics::PlaySound2D(this, Sound, Volume * 0.8f * Falloff);
}

FVector ALFCreature::RandomHomePoint() const
{
	return HomeLocation + FVector(
		FMath::FRandRange(-HomeRadiusCm, HomeRadiusCm),
		FMath::FRandRange(-HomeRadiusCm, HomeRadiusCm),
		0.f);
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

ALFGrazer* ALFCreature::FindHerdMate(float MaxDist) const
{
	ALFGrazer* Best = nullptr;
	float BestSq = MaxDist * MaxDist;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFGrazer> It(World); It; ++It)
		{
			ALFGrazer* Other = *It;
			if (!Other || Other == this || Other->IsPredated())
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

const TCHAR* ALFCreature::StateName(ECreatureState InState)
{
	switch (InState)
	{
	case ECreatureState::Idle: return TEXT("Idle");
	case ECreatureState::Wander: return TEXT("Wander");
	case ECreatureState::Flee: return TEXT("Flee");
	case ECreatureState::Chase: return TEXT("Chase");
	case ECreatureState::Feed: return TEXT("Feed");
	case ECreatureState::Sleep: return TEXT("Sleep");
	case ECreatureState::Regroup: return TEXT("Regroup");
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
