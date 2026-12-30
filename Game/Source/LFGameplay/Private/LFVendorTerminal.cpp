#include "LFVendorTerminal.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "LivingFrontierCharacter.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ALFVendorTerminal::ALFVendorTerminal()
{
	PrimaryActorTick.bCanEverTick = false;

	// Clients see the terminal; the purchase itself is server-only (same rule as the workbench).
	// Direct flag assignment - SetReplicates() on the CDO warns at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(false);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	RootComponent = BodyMesh;

	SignMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SignMesh"));
	SignMesh->SetupAttachment(RootComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CubeMesh.Object);
		SignMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RockMat(TEXT("/Game/Materials/M_Rock"));
	if (RockMat.Succeeded())
	{
		BodyMesh->SetMaterial(0, RockMat.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CrystalMat(TEXT("/Game/Materials/M_Crystal"));
	if (CrystalMat.Succeeded())
	{
		SignMesh->SetMaterial(0, CrystalMat.Object);
	}

	// A kiosk silhouette, distinct from the wide low bench and the hut: a narrow column with a
	// glowing sign slab above it, so a player can tell what it is from its outline alone.
	BodyMesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 2.6f));
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	SignMesh->SetRelativeScale3D(FVector(1.6f, 0.2f, 0.5f));
	SignMesh->SetRelativeLocation(FVector(0.f, 0.f, 290.f));

	// Authored supply terminal (Art/Source/generate_assets.py): plinth, tapered pedestal,
	// tilted screen slab and an emissive trim strip. Replaces the two untextured blockout
	// cubes that dominated the spawn view (KI-045); the floating sign slab is hidden.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> KioskMesh(TEXT("/Game/Art/Meshes/SM_VendorTerminal"));
	if (KioskMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(KioskMesh.Object);
		BodyMesh->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
		BodyMesh->SetRelativeLocation(FVector::ZeroVector);
		SignMesh->SetVisibility(false);
		SignMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	for (UStaticMeshComponent* Part : { BodyMesh, SignMesh })
	{
		Part->SetCollisionObjectType(ECC_WorldDynamic);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Part->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

void ALFVendorTerminal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// The kiosk variant decides what it sells and what the HUD prompt shows, so it must replicate;
	// the prices are class defaults on both sides and stay un-replicated.
	DOREPLIFETIME(ALFVendorTerminal, bSellsFerrite);
}

bool ALFVendorTerminal::TryBuyMedkit(ALivingFrontierCharacter* Buyer)
{
	if (!HasAuthority() || !Buyer)
	{
		return false;
	}

	// Inventory first: a buyer at the carried cap must be refused with nothing spent.
	if (Buyer->GetResourceCount(TEXT("Medkit")) >= MaxMedkits)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Yellow,
				FString::Printf(TEXT("Field Medkit cap reached (%d carried)."), MaxMedkits));
		}
		return false;
	}

	// Price gate inside SpendCredits: refuses with no mutation when short, so the item cannot be
	// granted for less than MedkitPrice and a double interaction cannot overdraw the balance.
	if (!Buyer->SpendCredits(MedkitPrice))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				FString::Printf(TEXT("Need %d credits for a Field Medkit (have %d)."), MedkitPrice, Buyer->GetCredits()));
		}
		return false;
	}

	Buyer->AddResource(TEXT("Medkit"), 1);
	UE_LOG(LogTemp, Log, TEXT("LF Vendor: %s bought a Field Medkit from '%s' for %d credits."),
		*Buyer->GetName(), *GetName(), MedkitPrice);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green,
			FString::Printf(TEXT("Bought a Field Medkit for %d credits."), MedkitPrice));
	}
	return true;
}

bool ALFVendorTerminal::TryBuyFerrite(ALivingFrontierCharacter* Buyer)
{
	if (!HasAuthority() || !Buyer)
	{
		return false;
	}

	// SpendCredits refuses with no mutation when the buyer is short, so the cache cannot be granted
	// for less than FerritePrice and a double interaction cannot overdraw the balance.
	if (!Buyer->SpendCredits(FerritePrice))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				FString::Printf(TEXT("Need %d credits for a Ferrite cache (have %d)."), FerritePrice, Buyer->GetCredits()));
		}
		return false;
	}

	Buyer->AddResource(TEXT("FerriteShard"), FerriteAmount);
	UE_LOG(LogTemp, Log, TEXT("LF Vendor: %s bought %d Ferrite Shard from \x27%s\x27 for %d credits."),
		*Buyer->GetName(), FerriteAmount, *GetName(), FerritePrice);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green,
			FString::Printf(TEXT("Bought %d Ferrite Shard for %d credits."), FerriteAmount, FerritePrice));
	}
	return true;
}

bool ALFVendorTerminal::TryBuy(ALivingFrontierCharacter* Buyer)
{
	// The interaction path calls this so the kiosk variant (replicated) decides the transaction;
	// there is no client-authored item choice.
	return bSellsFerrite ? TryBuyFerrite(Buyer) : TryBuyMedkit(Buyer);
}
