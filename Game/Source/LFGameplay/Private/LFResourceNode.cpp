#include "LFResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LivingFrontierCharacter.h"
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
	Collector->AddResource(ResourceId, YieldPerHarvest);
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
		Mesh->SetRelativeScale3D(FVector(1.4f * Scale, 1.4f * Scale, 2.8f * Scale));
	}
}

void ALFResourceNode::Respawn()
{
	if (!HasAuthority())
	{
		return;
	}
	ChargesRemaining = MaxCharges;
	Mesh->SetRelativeScale3D(FVector(1.4f, 1.4f, 2.8f));
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
}
