#include "LFWorkbench.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LivingFrontierCharacter.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ALFWorkbench::ALFWorkbench()
{
	PrimaryActorTick.bCanEverTick = false;

	// Clients see the bench; the crafting transaction itself is server-only (NETWORKING.md §7).
	// Direct flag assignment — SetReplicates() on the CDO warns at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(false);

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	RootComponent = BaseMesh;

	TopMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopMesh"));
	TopMesh->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		BaseMesh->SetStaticMesh(CubeMesh.Object);
		TopMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RockMat(TEXT("/Game/Materials/M_Rock"));
	if (RockMat.Succeeded())
	{
		BaseMesh->SetMaterial(0, RockMat.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CrystalMat(TEXT("/Game/Materials/M_Crystal"));
	if (CrystalMat.Succeeded())
	{
		TopMesh->SetMaterial(0, CrystalMat.Object);
	}

	BaseMesh->SetRelativeScale3D(FVector(2.4f, 1.2f, 1.1f));
	TopMesh->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
	TopMesh->SetRelativeScale3D(FVector(2.0f, 0.9f, 0.22f));

	// Authored bench (Art/Source/generate_assets.py, ~140cm long, origin at the feet). One mesh
	// replaces the two blockout slabs, so the original "top" part is hidden rather than left
	// floating where the elevated slab used to be.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BenchMesh(TEXT("/Game/Art/Meshes/SM_Workbench"));
	if (BenchMesh.Succeeded())
	{
		BaseMesh->SetStaticMesh(BenchMesh.Object);
		BaseMesh->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
		BaseMesh->SetRelativeLocation(FVector::ZeroVector);
		TopMesh->SetVisibility(false);
		TopMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	for (UStaticMeshComponent* Part : { BaseMesh, TopMesh })
	{
		Part->SetCollisionObjectType(ECC_WorldDynamic);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Part->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

bool ALFWorkbench::TryCraftScanner(ALivingFrontierCharacter* Collector)
{
	if (!HasAuthority() || !Collector)
	{
		return false;
	}
	if (Collector->HasScanner())
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Yellow, TEXT("Survey Scanner already crafted."));
		}
		return false;
	}
	if (!Collector->RemoveResource(RecipeResourceId, RecipeCost))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				FString::Printf(TEXT("Need %d x %s to craft Survey Scanner (have %d)."),
					RecipeCost, *RecipeResourceId.ToString(), Collector->GetResourceCount(RecipeResourceId)));
		}
		return false;
	}

	Collector->GrantScanner();
	// Crafting is the second XP source: it rewards converting resources, not just hoarding them.
	Collector->AwardXp(XpPerCraft);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Green, TEXT("Survey Scanner crafted! Interact range extended."));
	}
	return true;
}

bool ALFWorkbench::TryCraftMedkit(ALivingFrontierCharacter* Collector)
{
	if (!HasAuthority() || !Collector)
	{
		return false;
	}
	const FName MedkitId(TEXT("Medkit"));
	const int32 Held = Collector->GetResourceCount(MedkitId);
	if (Held >= MaxMedkits)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Yellow,
				FString::Printf(TEXT("Already carrying %d Field Medkits (max %d)."), Held, MaxMedkits));
		}
		return false;
	}
	if (!Collector->RemoveResource(RecipeResourceId, MedkitCost))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				FString::Printf(TEXT("Need %d x %s to craft a Field Medkit (have %d)."),
					MedkitCost, *RecipeResourceId.ToString(), Collector->GetResourceCount(RecipeResourceId)));
		}
		return false;
	}

	Collector->AddResource(MedkitId, 1);
	Collector->AwardXp(XpPerMedkit);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Green,
			FString::Printf(TEXT("Field Medkit crafted (now %d). Press H to use."), Collector->GetResourceCount(MedkitId)));
	}
	return true;
}
