#include "LFAutoTestReporter.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "LFGameplay.h"
#include "LFResourceNode.h"
#include "LivingFrontierCharacter.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ALFAutoTestReporter::ALFAutoTestReporter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true; // test hook: every client must see the counters
	SetCanBeDamaged(false);
	SetActorHiddenInGame(true);
}

void ALFAutoTestReporter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFAutoTestReporter, ServerTicks);
	DOREPLIFETIME(ALFAutoTestReporter, ServerHarvests);
	DOREPLIFETIME(ALFAutoTestReporter, AuthorityChecksPassed);
	DOREPLIFETIME(ALFAutoTestReporter, AuthorityChecksFailed);
}

void ALFAutoTestReporter::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	// One-shot, server-only proof of the interaction gate. Delayed so a client can connect first
	// and observe the resulting counter change arrive over the wire.
	GetWorldTimerManager().SetTimer(SelfCheckTimer, this, &ALFAutoTestReporter::RunAuthoritySelfCheck, 8.f, false);
}

void ALFAutoTestReporter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!HasAuthority())
	{
		// Client-side authority proof: a client process attempting a direct inventory write must be
		// refused by the HasAuthority guard, and its own read must not move. Run once, then report.
		if (!bClientWriteChecked)
		{
			bClientWriteChecked = true;
			if (ALivingFrontierCharacter* ClientPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				static const FName ProbeId(TEXT("FerriteShard"));
				const int32 BeforeWrite = ClientPawn->GetResourceCount(ProbeId);
				ClientPawn->AddResource(ProbeId, 99);
				const int32 AfterWrite = ClientPawn->GetResourceCount(ProbeId);
				if (AfterWrite == BeforeWrite)
				{
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: authority check 3 pass - client-side inventory write ignored (%d -> %d)."),
						BeforeWrite, AfterWrite);
				}
				else
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: AUTHORITY CHECK 3 FAILED - client mutated its own inventory (%d -> %d)."),
						BeforeWrite, AfterWrite);
				}
			}
		}

		// Prove the counter arrived from the server rather than being simulated here.
		// Print once per second using the replicated value only.
		TickAccumulator += DeltaSeconds;
		if (TickAccumulator >= 1.f)
		{
			TickAccumulator -= 1.f;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: replicated server tick %d, harvests %d, authority checks %d pass / %d fail (local net mode %d)"),
				ServerTicks, ServerHarvests, AuthorityChecksPassed, AuthorityChecksFailed, static_cast<int32>(World->GetNetMode()));
		}
		return;
	}

	TickAccumulator += DeltaSeconds;
	if (TickAccumulator >= 1.f)
	{
		TickAccumulator -= 1.f;
		++ServerTicks;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: tick %d (harvests %d)"), ServerTicks, ServerHarvests);
	}
}

void ALFAutoTestReporter::RecordServerHarvest()
{
	if (!HasAuthority())
	{
		return;
	}
	++ServerHarvests;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authoritative harvest recorded (%d)"), ServerHarvests);
}

void ALFAutoTestReporter::RunAuthoritySelfCheck()
{
	if (!HasAuthority())
	{
		return;
	}

	// Repeat until a real player pawn exists: on a listen server with no controller there is
	// nothing to drive, and a check that never ran must never be reported as a pass.
	ALivingFrontierCharacter* Pawn = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
			if (Pawn)
			{
				break;
			}
		}
	}

	if (!Pawn)
	{
		if (++SelfCheckAttempts < 60)
		{
			GetWorldTimerManager().SetTimer(SelfCheckTimer, this, &ALFAutoTestReporter::RunAuthoritySelfCheck, 2.f, false);
			return;
		}
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: authority self-check skipped - no player pawn after %d attempts."), SelfCheckAttempts);
		return;
	}

	ALFResourceNode* Node = nullptr;
	for (TActorIterator<ALFResourceNode> It(GetWorld()); It; ++It)
	{
		if (It->GetActorLocation().Z > -1000.f)
		{
			Node = *It;
			break;
		}
	}
	if (!Node)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: authority self-check skipped - no resource node in world."));
		return;
	}

	const int32 PackedBefore = Pawn->GetResourceCount(Node->ResourceId);

	// Check 1 (must fail): the server rejects an out-of-range interaction even though the client
	// never gets to choose the actor - this is the difficulty gate, not a trust-the-client path.
	Pawn->SetActorLocation(Node->GetActorLocation() + FVector(100000.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bFarHarvest = Pawn->TryInteractWith(Node);
	const int32 PackedAfterFar = Pawn->GetResourceCount(Node->ResourceId);
	if (bFarHarvest || PackedAfterFar != PackedBefore)
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 1 FAILED - out-of-range harvest was accepted (delta %d)."), PackedAfterFar - PackedBefore);
	}
	else
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 1 pass - out-of-range harvest rejected."));
	}

	// Check 2 (must succeed): in range, the same production gate accepts the harvest and only the
	// server's inventory changes.
	Pawn->SetActorLocation(Node->GetActorLocation() + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bNearHarvest = Pawn->TryInteractWith(Node);
	const int32 PackedAfterNear = Pawn->GetResourceCount(Node->ResourceId);
	if (!bNearHarvest || PackedAfterNear <= PackedAfterFar)
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 2 FAILED - in-range harvest rejected (held %d, was %d)."), PackedAfterNear, PackedAfterFar);
	}
	else
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 2 pass - in-range harvest accepted, inventory %d -> %d."), PackedAfterFar, PackedAfterNear);
	}

	// Check 3 (client-side authority) is not run here on purpose: on a server a direct
	// AddResource *must* succeed, because that is what authority means. Writing inventory
	// directly proves nothing server-side; the meaningful test is that a client cannot, which
	// runs in the !HasAuthority() branch of Tick() and reports "authority check 3" there.

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority self-check complete - %d passed, %d failed."), AuthorityChecksPassed, AuthorityChecksFailed);
}
