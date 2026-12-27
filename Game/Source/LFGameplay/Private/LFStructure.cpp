#include "LFStructure.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"
#include "LivingFrontierCharacter.h"
#include "LFPersistenceComponent.h"
#include "LFSettlementRegistry.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ALFStructure::ALFStructure()
{
	PrimaryActorTick.bCanEverTick = false;

	// Every client must see what was built. Direct flag assignment, not SetReplicates():
	// the setter runs against the CDO before initialization and warns at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RockMat(TEXT("/Game/Materials/M_Rock"));
	if (RockMat.Succeeded())
	{
		Mesh->SetMaterial(0, RockMat.Object);
	}

	// A habitable hut footprint: wide enough to walk around, low enough to see over.
	Mesh->SetRelativeScale3D(FVector(4.f, 4.f, 3.f));
	// The cube's origin is its centre, so lift it half its height to sit on the ground.
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, 150.f));

	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void ALFStructure::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFStructure, bConstructionComplete);
	DOREPLIFETIME(ALFStructure, OwnerCharacterName);
	DOREPLIFETIME(ALFStructure, OwnerId);
	DOREPLIFETIME(ALFStructure, StructureId);
}

FString ALFStructure::GetCostDescription() const
{
	return FString::Printf(TEXT("%d x %s"), CostAmount, *CostResourceId.ToString());
}

bool ALFStructure::TryCompleteConstruction(ALivingFrontierCharacter* Builder)
{
	// Server-only: this is the transaction, not a request. A client calling it changes nothing.
	if (!HasAuthority() || !Builder)
	{
		return false;
	}

	// Idempotence guard: a structure can only be paid for once, so a doubled RPC (a lagging
	// client resending, or a bug retrying) cannot charge the builder twice for one building.
	if (bConstructionComplete)
	{
		return true;
	}

	// Settlement permission gate (anti-griefing). Checked before any charge so a refused build
	// costs the player nothing. The registry is a lazy server-side singleton, so this cannot be
	// silently skipped by forgetting to spawn it.
	//
	// Ownership is keyed on the stable character id, not the display name (KI-026): two players
	// sharing a name must not be treated as one owner. Reusing ULFPersistenceComponent's
	// derivation keeps settlement ownership and save identity the same identifier rather than
	// inventing a second, subtly different one.
	const FString BuilderName = Builder->GetPlayerState() ? Builder->GetPlayerState()->GetPlayerName() : Builder->GetName();
	const FString BuilderOwnerId = ULFPersistenceComponent::MakeCharacterId(BuilderName);
	if (ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld()))
	{
		FString ExistingSettlement;
		if (!Registry->CanBuildAt(GetActorLocation(), BuilderOwnerId, ExistingSettlement))
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
					FString::Printf(TEXT("Cannot build here: this is %s's settlement."), *ExistingSettlement));
			}
			return false;
		}
	}

	// RemoveResource is itself server-only and refuses to go negative, so an under-resourced
	// builder fails here with no partial charge.
	if (!Builder->RemoveResource(CostResourceId, CostAmount))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				FString::Printf(TEXT("Need %s to build (have %d)."),
					*GetCostDescription(), Builder->GetResourceCount(CostResourceId)));
		}
		return false;
	}

	bConstructionComplete = true;
	OwnerCharacterName = BuilderName;
	OwnerId = BuilderOwnerId;
	// Deterministic from the placement, not random: the same building at the same spot always
	// produces the same id, so a save/restore round trip cannot accumulate duplicates.
	// RoundToInt32, not RoundToInt: FVector components are doubles in UE5 and RoundToInt takes a
	// float, so the float overload would silently narrow a world coordinate.
	StructureId = FString::Printf(TEXT("struct_%d_%d_%d"),
		FMath::RoundToInt32(GetActorLocation().X),
		FMath::RoundToInt32(GetActorLocation().Y),
		FMath::RoundToInt32(GetActorLocation().Z));
	OnRep_ConstructionComplete();

	// Record the structure in the territory it just joined or founded, so later builds by other
	// players are refused (that is what makes the check above meaningful).
	if (ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld()))
	{
		Registry->RegisterStructure(this, BuilderOwnerId, BuilderName);
	}

	Builder->AwardXp(XpPerBuild);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Green,
			FString::Printf(TEXT("Structure built by %s. Settlement expanded."), *OwnerCharacterName));
	}
	return true;
}

void ALFStructure::RestoreOwnership(const FString& InOwnerId, const FString& InOwnerName, const FString& InStructureId)
{
	if (!HasAuthority())
	{
		return;
	}

	// Restoring is not a build: no charge, no XP, no settlement registration. The structure was
	// already paid for in an earlier session, so re-running the transaction here would either
	// double-charge nobody (no builder pawn) or credit XP for a building that already earned it.
	OwnerId = InOwnerId;
	OwnerCharacterName = InOwnerName;
	StructureId = InStructureId;
	bConstructionComplete = true;
	OnRep_ConstructionComplete();
}

void ALFStructure::OnRep_ConstructionComplete()
{
	// Presentation hook. The mesh is already visible on spawn; keeping this explicit means a
	// later build-up animation (or a "under construction" look) has one place to live, and
	// clients that receive the actor mid-placement still end in the completed state.
	if (bConstructionComplete)
	{
		Mesh->SetVisibility(true);
	}
}
