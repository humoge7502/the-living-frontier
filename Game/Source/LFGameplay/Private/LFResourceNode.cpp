#include "LFResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LivingFrontierCharacter.h"
#include "LFGameplay.h"
#include "LFWorldEventDirector.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ALFResourceNode::ALFResourceNode()
{
	PrimaryActorTick.bCanEverTick = false;

	// Phase 2: node state is owned by the server and replicated to clients.
	// Assign the flag directly rather than via SetReplicates(): the setter runs against the class
	// default object before the actor is initialized and emits LogActor warnings at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone"));
	if (ConeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(ConeMesh.Object);
	}
	// Crystal look comes from the Phase 1 material assets (Tools/world-generator/make_landing_basin.py).
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CrystalMat(TEXT("/Game/Materials/M_Crystal"));
	if (CrystalMat.Succeeded())
	{
		Mesh->SetMaterial(0, CrystalMat.Object);
	}
	Mesh->SetRelativeScale3D(FVector(1.4f, 1.4f, 2.8f));

	// Authored ferrite deposit (Art/Source/generate_assets.py). Replacing the cone means the
	// charge-dependent scale below must be expressed against a unit-scale mesh, so drop the
	// blockout-specific 2.8x stretch and let the exported size stand.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ClusterMesh(TEXT("/Game/Art/Meshes/SM_FerriteCluster"));
	if (ClusterMesh.Succeeded())
	{
		Mesh->SetStaticMesh(ClusterMesh.Object);
		// The authored mesh carries its own crystal materials; clear the cone override.
		Mesh->SetMaterial(0, nullptr);
		Mesh->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
		bUsingAuthoredMesh = true;
	}

	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

void ALFResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFResourceNode, ChargesRemaining);
}

void ALFResourceNode::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		ChargesRemaining = MaxCharges;
	}
	ApplyDepletionState();
}

bool ALFResourceNode::Harvest(ALivingFrontierCharacter* Collector)
{
	if (!HasAuthority() || !Collector || ChargesRemaining <= 0)
	{
		return false;
	}

	--ChargesRemaining;
	// Dynamic world event (Aether Bloom): while the replicated director flag is on, a Ferrite
	// harvest yields double. Server-only authority: the flag is server-simulated, the multiplier
	// is applied here in the same server path that mutates the inventory, so a client cannot
	// influence it.
	int32 Yield = YieldPerHarvest;
	if (ResourceId == FName(TEXT("FerriteShard")))
	{
		if (const ALFWorldEventDirector* Director = ALFWorldEventDirector::Find(this))
		{
			if (Director->IsBloomActive())
			{
				Yield *= 2;
				UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Aether Bloom doubled the ferrite yield at %s to %d."), *GetName(), Yield);
			}
		}
	}
	Collector->AddResource(ResourceId, Yield);
	// Server-authoritative bounty: paid from the same gate as the resource, so a client cannot
	// mint credits by calling this directly (AddCredits no-ops without authority anyway).
	int32 Bounty = CreditBountyPerHarvest;
	if (const ALFWorldEventDirector* BountyDirector = ALFWorldEventDirector::Find(this))
	{
		if (BountyDirector->IsSalvageRushActive())
		{
			Bounty *= 2;
			UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Salvage Rush doubled the harvest credits at %s to %d."), *GetName(), Bounty);
		}
	}
	Collector->AddCredits(Bounty);
	// Gathering is the primary XP source: it rewards the loop the game is actually built around
	// rather than an abstract kill count. Scaled by yield so richer nodes are worth more.
	Collector->AwardXp(XpPerHarvest);
	ApplyDepletionState();

	if (ChargesRemaining <= 0)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &ALFResourceNode::Respawn, 20.f, false);
	}
	return true;
}

void ALFResourceNode::OnRep_Charges()
{
	ApplyDepletionState();
}

void ALFResourceNode::ApplyDepletionState()
{
	if (!Mesh)
	{
		return;
	}

	const bool bDepleted = ChargesRemaining <= 0;
	SetActorHiddenInGame(bDepleted);
	SetActorEnableCollision(!bDepleted);
	if (!bDepleted)
	{
		const float Scale = 0.65f + 0.35f * (static_cast<float>(ChargesRemaining) / FMath::Max(1, MaxCharges));
		// Base size differs by art path: the blockout cone needs its 1.4 x 2.8 stretch, the
		// authored cluster is already authored at real size.
		if (bUsingAuthoredMesh)
		{
			Mesh->SetRelativeScale3D(FVector(Scale, Scale, Scale));
		}
		else
		{
			Mesh->SetRelativeScale3D(FVector(1.4f * Scale, 1.4f * Scale, 2.8f * Scale));
		}
	}
}

void ALFResourceNode::Respawn()
{
	if (!HasAuthority())
	{
		return;
	}
	ChargesRemaining = MaxCharges;
	Mesh->SetRelativeScale3D(bUsingAuthoredMesh ? FVector(1.f, 1.f, 1.f) : FVector(1.4f, 1.4f, 2.8f));
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
}
