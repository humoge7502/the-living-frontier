#include "LFBlockoutGenerator.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "LFDiscoverySite.h"
#include "LFResourceNode.h"
#include "LFWorkbench.h"
#include "LFVendorTerminal.h"
#include "LFGrazer.h"
#include "LFPredator.h"
#include "LFWorld.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* RockMesh = TEXT("/Game/Art/Meshes/SM_Rock");
	const TCHAR* RockOutcropMesh = TEXT("/Game/Art/Meshes/SM_RockOutcrop");
	const TCHAR* TreeMesh = TEXT("/Game/Art/Meshes/SM_AlienTree");
	const TCHAR* SpireTreeMesh = TEXT("/Game/Art/Meshes/SM_SpireTree");
	const TCHAR* ShrubMesh = TEXT("/Game/Art/Meshes/SM_Shrub");
	const TCHAR* GrassMesh = TEXT("/Game/Art/Meshes/SM_GrassTuft");
	const TCHAR* BioFloraMesh = TEXT("/Game/Art/Meshes/SM_BioFlora");
	const TCHAR* PillarMesh = TEXT("/Game/Art/Meshes/SM_RuinPillar");
	const TCHAR* MonolithMesh = TEXT("/Game/Art/Meshes/SM_Monolith");
	const TCHAR* KeepAuthoredMaterials = TEXT("");

	void SetSpawnedLabel(AActor* Actor, const FString& Label)
	{
#if WITH_EDITOR
		if (Actor)
		{
			Actor->SetActorLabel(Label);
		}
#else
		(void)Actor;
		(void)Label;
#endif
	}

	bool IsInsidePondOrSpawnClear(const FVector& Pos, float PondMarginCm = 3000.f, float SpawnMarginCm = 1100.f)
	{
		if (FVector2D(Pos.X, Pos.Y).Size() < SpawnMarginCm)
		{
			return true;
		}
		if (FVector2D::Distance(FVector2D(Pos.X, Pos.Y), FVector2D(4500.f, 7800.f)) < PondMarginCm)
		{
			return true;
		}
		return false;
	}

	// Real shoreline radius (cm) of SM_WaterPlane at a world bearing around the pond centre:
	// same wobbly polar outline authored in generate_assets.py (mean 28 m, reaches ~33 m).
	float PondOutlineRadiusCm(float AngleRad)
	{
		return 2800.f * (1.f + 0.12f * FMath::Sin(3.f * AngleRad + 0.4f) + 0.07f * FMath::Cos(5.f * AngleRad - 0.9f));
	}
}

ALFBlockoutGenerator::ALFBlockoutGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

UHierarchicalInstancedStaticMeshComponent* ALFBlockoutGenerator::CreateSceneryHISM(
	const TCHAR* CompName, const TCHAR* MeshPath, bool bEnableCollision, float CullStartCm, float CullEndCm)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
	if (!Mesh)
	{
		return nullptr;
	}

	UHierarchicalInstancedStaticMeshComponent* HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, CompName);
	if (!HISM)
	{
		return nullptr;
	}

	HISM->SetupAttachment(RootComponent);
	HISM->SetStaticMesh(Mesh);
	HISM->SetMobility(EComponentMobility::Static);
	HISM->SetCullDistances(FMath::RoundToInt(CullStartCm), FMath::RoundToInt(CullEndCm));
	HISM->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	if (bEnableCollision)
	{
		HISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		HISM->SetCollisionObjectType(ECC_WorldStatic);
		HISM->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	else
	{
		HISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HISM->SetCastShadow(CullEndCm > 16000.f);
	}
	HISM->RegisterComponent();
	return HISM;
}

void ALFBlockoutGenerator::BuildEcologicalScenery()
{
	UHierarchicalInstancedStaticMeshComponent* RockHISM = CreateSceneryHISM(TEXT("HISM_Rocks"), RockMesh, true, 16000.f, 24000.f);
	UHierarchicalInstancedStaticMeshComponent* OutcropHISM = CreateSceneryHISM(TEXT("HISM_Outcrops"), RockOutcropMesh, true, 28000.f, 42000.f);
	UHierarchicalInstancedStaticMeshComponent* TreeHISM = CreateSceneryHISM(TEXT("HISM_AlienTrees"), TreeMesh, true, 24000.f, 36000.f);
	UHierarchicalInstancedStaticMeshComponent* SpireHISM = CreateSceneryHISM(TEXT("HISM_SpireTrees"), SpireTreeMesh, true, 28000.f, 40000.f);
	UHierarchicalInstancedStaticMeshComponent* ShrubHISM = CreateSceneryHISM(TEXT("HISM_Shrubs"), ShrubMesh, false, 11000.f, 18000.f);
	UHierarchicalInstancedStaticMeshComponent* GrassHISM = CreateSceneryHISM(TEXT("HISM_Grass"), GrassMesh, false, 7000.f, 12500.f);
	UHierarchicalInstancedStaticMeshComponent* BioHISM = CreateSceneryHISM(TEXT("HISM_BioFlora"), BioFloraMesh, false, 9000.f, 16000.f);

	FRandomStream Eco(20261231);

	const TArray<FVector2D> GroveCenters = {
		FVector2D(4500.f, 7800.f),
		FVector2D(-5200.f, 6400.f),
		FVector2D(8600.f, -3800.f),
		FVector2D(-7800.f, -5400.f),
		FVector2D(2600.f, -9200.f),
		FVector2D(-11200.f, 2200.f),
		FVector2D(12400.f, 6200.f),
		FVector2D(-3400.f, 12800.f),
		FVector2D(10200.f, -10800.f),
		FVector2D(-12600.f, -8800.f),
	};

	for (const FVector2D& Center : GroveCenters)
	{
		const bool bIsPond = FVector2D::Distance(Center, FVector2D(4500.f, 7800.f)) < 200.f;
		const float MinR = bIsPond ? 3050.f : 400.f;
		const float MaxR = bIsPond ? 5800.f : 3600.f;

		const int32 TreesInGrove = bIsPond ? 14 : 10;
		for (int32 i = 0; i < TreesInGrove; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = Eco.FRandRange(MinR, MaxR);
			const FVector Pos(Center.X + FMath::Cos(A) * R, Center.Y + FMath::Sin(A) * R, 0.f);
			if (IsInsidePondOrSpawnClear(Pos, 2950.f, 1400.f) || FVector2D(Pos.X, Pos.Y).Size() > 19200.f)
			{
				continue;
			}
			const FRotator Rot(Eco.FRandRange(-3.f, 3.f), Eco.FRandRange(0.f, 360.f), Eco.FRandRange(-3.f, 3.f));
			if (Eco.FRand() < 0.62f && TreeHISM)
			{
				const float S = Eco.FRandRange(0.75f, 1.55f);
				TreeHISM->AddInstance(FTransform(Rot, Pos + FVector(0.f, 0.f, -12.f * S), FVector(S)));
			}
			else if (SpireHISM)
			{
				const float S = Eco.FRandRange(0.80f, 1.45f);
				SpireHISM->AddInstance(FTransform(Rot, Pos + FVector(0.f, 0.f, -12.f * S), FVector(S)));
			}
		}

		const int32 ShrubsInGrove = bIsPond ? 54 : 36;
		for (int32 i = 0; i < ShrubsInGrove; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = Eco.FRandRange(bIsPond ? 2850.f : 200.f, MaxR + 900.f);
			const FVector Pos(Center.X + FMath::Cos(A) * R, Center.Y + FMath::Sin(A) * R, 0.f);
			if (IsInsidePondOrSpawnClear(Pos, 2800.f, 950.f) || FVector2D(Pos.X, Pos.Y).Size() > 19400.f)
			{
				continue;
			}
			if (ShrubHISM)
			{
				const float S = Eco.FRandRange(0.70f, 1.65f);
				ShrubHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -5.f * S), FVector(S)));
			}
		}

		const int32 GrassInGrove = bIsPond ? 180 : 120;
		for (int32 i = 0; i < GrassInGrove; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = Eco.FRandRange(bIsPond ? 2750.f : 150.f, MaxR + 1400.f);
			const FVector Pos(Center.X + FMath::Cos(A) * R, Center.Y + FMath::Sin(A) * R, 0.f);
			if (IsInsidePondOrSpawnClear(Pos, 2700.f, 700.f) || FVector2D(Pos.X, Pos.Y).Size() > 19500.f)
			{
				continue;
			}
			if (GrassHISM)
			{
				const float S = Eco.FRandRange(0.85f, 1.85f);
				GrassHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -4.f), FVector(S, S, S * Eco.FRandRange(0.8f, 1.3f))));
			}
		}

		const int32 BioInGrove = bIsPond ? 24 : 16;
		for (int32 i = 0; i < BioInGrove; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = Eco.FRandRange(bIsPond ? 2900.f : 250.f, MaxR * 0.85f);
			const FVector Pos(Center.X + FMath::Cos(A) * R, Center.Y + FMath::Sin(A) * R, 0.f);
			if (IsInsidePondOrSpawnClear(Pos, 2850.f, 1100.f) || FVector2D(Pos.X, Pos.Y).Size() > 19200.f)
			{
				continue;
			}
			if (BioHISM)
			{
				const float S = Eco.FRandRange(0.75f, 1.55f);
				BioHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -4.f), FVector(S)));
			}
		}
	}

	for (int32 i = 0; i < 42; ++i)
	{
		const FVector Pos = RandomGroundPoint(Eco, 2400.f, 19500.f);
		if (IsInsidePondOrSpawnClear(Pos, 3200.f, 1600.f))
		{
			continue;
		}
		if (OutcropHISM)
		{
			const float S = Eco.FRandRange(0.75f, 1.65f);
			const FRotator Rot(Eco.FRandRange(-4.f, 4.f), Eco.FRandRange(0.f, 360.f), Eco.FRandRange(-4.f, 4.f));
			OutcropHISM->AddInstance(FTransform(Rot, Pos + FVector(0.f, 0.f, -35.f * S), FVector(S, S * Eco.FRandRange(0.8f, 1.25f), S * Eco.FRandRange(0.75f, 1.3f))));
		}
		for (int32 k = 0; k < 3; ++k)
		{
			if (RockHISM)
			{
				const float A = Eco.FRandRange(0.f, 2.f * PI);
				const float D = Eco.FRandRange(220.f, 650.f);
				const FVector RPos = Pos + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
				const float RS = Eco.FRandRange(0.55f, 1.65f);
				RockHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), RPos + FVector(0.f, 0.f, -10.f * RS), FVector(RS, RS * Eco.FRandRange(0.8f, 1.25f), RS * Eco.FRandRange(0.7f, 1.15f))));
			}
		}
	}

	for (int32 i = 0; i < 65; ++i)
	{
		const FVector Pos = RandomGroundPoint(Eco, 1400.f, 19000.f);
		if (IsInsidePondOrSpawnClear(Pos, 2850.f, 1200.f))
		{
			continue;
		}
		if (RockHISM)
		{
			const float S = Eco.FRandRange(0.45f, 1.55f);
			RockHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -8.f * S), FVector(S, S * Eco.FRandRange(0.75f, 1.25f), S * Eco.FRandRange(0.7f, 1.15f))));
		}
	}

	for (int32 i = 0; i < 45; ++i)
	{
		const FVector Pos = RandomGroundPoint(Eco, 2200.f, 19000.f);
		if (IsInsidePondOrSpawnClear(Pos, 3050.f, 1600.f))
		{
			continue;
		}
		const FRotator Rot(Eco.FRandRange(-2.f, 2.f), Eco.FRandRange(0.f, 360.f), Eco.FRandRange(-2.f, 2.f));
		if (Eco.FRand() < 0.55f && TreeHISM)
		{
			const float S = Eco.FRandRange(0.75f, 1.45f);
			TreeHISM->AddInstance(FTransform(Rot, Pos + FVector(0.f, 0.f, -10.f * S), FVector(S)));
		}
		else if (SpireHISM)
		{
			const float S = Eco.FRandRange(0.80f, 1.35f);
			SpireHISM->AddInstance(FTransform(Rot, Pos + FVector(0.f, 0.f, -10.f * S), FVector(S)));
		}
	}

	for (int32 i = 0; i < 650; ++i)
	{
		const FVector Pos = RandomGroundPoint(Eco, 850.f, 19200.f);
		if (IsInsidePondOrSpawnClear(Pos, 2750.f, 700.f))
		{
			continue;
		}
		if (GrassHISM)
		{
			const float S = Eco.FRandRange(0.75f, 1.65f);
			GrassHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -4.f), FVector(S)));
		}
	}

	for (int32 i = 0; i < 180; ++i)
	{
		const FVector Pos = RandomGroundPoint(Eco, 1000.f, 19000.f);
		if (IsInsidePondOrSpawnClear(Pos, 2850.f, 950.f))
		{
			continue;
		}
		if (ShrubHISM)
		{
			const float S = Eco.FRandRange(0.70f, 1.50f);
			ShrubHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -5.f * S), FVector(S)));
		}
	}

	// Cycle 10 pond-rim understory: dense reed/grass, shrubs and bio-flora hugging the real
	// wobbly shoreline outline (R(a)..R(a)+650 cm), placed on the existing HISM components so
	// draw calls stay flat. Damp moss band + water edge now read as a living riparian zone.
	{
		const FVector2D Pond(4500.f, 7800.f);
		const int32 RimGrass = 260;
		for (int32 i = 0; i < RimGrass; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = PondOutlineRadiusCm(A) + Eco.FRandRange(140.f, 680.f);
			const FVector Pos(Pond.X + FMath::Cos(A) * R, Pond.Y + FMath::Sin(A) * R, 0.f);
			if (GrassHISM)
			{
				const float S = Eco.FRandRange(0.85f, 1.75f);
				GrassHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -4.f), FVector(S, S, S * Eco.FRandRange(0.9f, 1.4f))));
			}
		}
		const int32 RimShrubs = 64;
		for (int32 i = 0; i < RimShrubs; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = PondOutlineRadiusCm(A) + Eco.FRandRange(260.f, 900.f);
			const FVector Pos(Pond.X + FMath::Cos(A) * R, Pond.Y + FMath::Sin(A) * R, 0.f);
			if (ShrubHISM)
			{
				const float S = Eco.FRandRange(0.65f, 1.25f);
				ShrubHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -5.f * S), FVector(S)));
			}
		}
		const int32 RimBio = 34;
		for (int32 i = 0; i < RimBio; ++i)
		{
			const float A = Eco.FRandRange(0.f, 2.f * PI);
			const float R = PondOutlineRadiusCm(A) + Eco.FRandRange(220.f, 560.f);
			const FVector Pos(Pond.X + FMath::Cos(A) * R, Pond.Y + FMath::Sin(A) * R, 0.f);
			if (BioHISM)
			{
				const float S = Eco.FRandRange(0.70f, 1.35f);
				BioHISM->AddInstance(FTransform(FRotator(0.f, Eco.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -4.f), FVector(S)));
			}
		}
	}
}

void ALFBlockoutGenerator::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	BuildEcologicalScenery();

	if (!HasAuthority())
	{
		return;
	}

	FRandomStream Stream(1337);

	if (UStaticMesh* PadMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube")))
	{
		FActorSpawnParameters PadParams;
		PadParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AStaticMeshActor* Pad = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
			FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -100.f), FVector(40.f, 40.f, 2.f)), PadParams))
		{
			UStaticMeshComponent* PadComp = Pad->GetStaticMeshComponent();
			PadComp->SetStaticMesh(PadMesh);
			Pad->SetActorHiddenInGame(true);
			Pad->SetActorEnableCollision(true);
			PadComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			PadComp->SetCollisionObjectType(ECC_WorldStatic);
			PadComp->SetCollisionResponseToAllChannels(ECR_Block);
			PadComp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
			SetSpawnedLabel(Pad, TEXT("LF_SpawnPad"));
		}
	}

	for (int32 i = 0; i < 70; ++i)
	{
		RandomGroundPoint(Stream, 1200.f, 18000.f);
		Stream.FRandRange(0.5f, 1.8f);
		Stream.FRandRange(0.f, 360.f);
		Stream.FRandRange(0.75f, 1.25f);
		Stream.FRandRange(0.7f, 1.15f);
	}

	for (int32 i = 0; i < 90; ++i)
	{
		RandomGroundPoint(Stream, 1500.f, 18500.f);
		Stream.FRandRange(0.7f, 1.5f);
		Stream.FRandRange(0.f, 360.f);
	}

	for (int32 i = 0; i < 26; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 900.f, 14000.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALFResourceNode* Node = World->SpawnActor<ALFResourceNode>(ALFResourceNode::StaticClass(),
			FTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, -8.f), FVector::OneVector), Params);
		if (Node)
		{
			SetSpawnedLabel(Node, FString::Printf(TEXT("LF_Ferrite_%02d"), i));
		}
	}

	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform BenchT = FTransform(FRotator(0.f, 180.f, 0.f), FVector(420.f, 0.f, 0.f), FVector::OneVector);
		{
			FActorSpawnParameters VendorParams;
			VendorParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FTransform VendorT = FTransform(FRotator(0.f, 180.f, 0.f), FVector(420.f, 180.f, 0.f), FVector::OneVector);
			if (ALFVendorTerminal* Vendor = World->SpawnActor<ALFVendorTerminal>(ALFVendorTerminal::StaticClass(), VendorT, VendorParams))
			{
				SetSpawnedLabel(Vendor, TEXT("LF_Vendor"));

				if (ALFVendorTerminal* CacheVendor = World->SpawnActor<ALFVendorTerminal>(ALFVendorTerminal::StaticClass(),
					FTransform(FRotator(0.f, 180.f, 0.f), FVector(420.f, -180.f, 0.f), FVector::OneVector), VendorParams))
				{
					CacheVendor->bSellsFerrite = true;
					SetSpawnedLabel(CacheVendor, TEXT("LF_Vendor_Ferrite"));
				}
			}
		}
		if (ALFWorkbench* Bench = World->SpawnActor<ALFWorkbench>(ALFWorkbench::StaticClass(), BenchT, Params))
		{
			SetSpawnedLabel(Bench, TEXT("LF_Workbench"));
		}
	}

	struct FLFSiteSeed
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Lore;
		float BearingDeg;
		float RadiusCm;
	};
	static const FLFSiteSeed SiteSeeds[] =
	{
		{ TEXT("Site_Basin_Anomaly"), TEXT("Basin Anomaly"),
		  TEXT("A lens of warped air hangs a metre above the regolith. Instruments disagree about which way is down."),
		  35.f, 3200.f },
		{ TEXT("Site_Crystal_Field"), TEXT("Resonant Crystal Field"),
		  TEXT("Ferrite shards here grew in spirals. Struck together they ring a note no survey drone can record."),
		  140.f, 6800.f },
		{ TEXT("Site_Ruin_Spire"), TEXT("Sunken Spire"),
		  TEXT("A ribbed column, half-buried. Whatever built it used a seam pattern repeated nowhere else on this world."),
		  250.f, 11500.f },
		{ TEXT("Site_Debris_Lander"), TEXT("First-Lander Wreck"),
		  TEXT("Not our lander. The hull plating is stamped with a survey sigil that predates the colony charter."),
		  305.f, 15200.f },
		{ TEXT("Site_Obsidian_Arch"), TEXT("Obsidian Arch"),
		  TEXT("A black span of fused stone, too smooth to be volcanic. The shadow it casts points the wrong way at noon."),
		  70.f, 9500.f },
		{ TEXT("Site_Singing_Flats"), TEXT("Singing Flats"),
		  TEXT("Wind over these flats hums a single low note. Grazers gather here and stand motionless for hours."),
		  200.f, 13000.f },
		{ TEXT("Site_Choir_Ruins"), TEXT("Choir Ruins"),
		  TEXT("Nine broken pillars in a ring. Each carries the same worn inscription, but a different letter has been chiselled out."),
		  275.f, 17500.f },
		{ TEXT("Site_Glass_Tide"), TEXT("Glass Tide"),
		  TEXT("The ground here is fused into a sheet of ripple-marked glass, every wave frozen mid-break. It is warm to the touch hours after dusk."),
		  110.f, 8200.f },
		{ TEXT("Site_Quiet_Monolith"), TEXT("Quiet Monolith"),
		  TEXT("A single black slab, taller than the survey mast. Every instrument aimed at it reports the same temperature as the observer's hand."),
		  225.f, 14200.f },
		{ TEXT("Site_Ember_Causeway"), TEXT("Ember Causeway"),
		  TEXT("A causeway of fitted stone runs arrow-straight for sixty paces, then stops mid-basin as if the ground it crossed had been removed. Its joints still hold a faint warmth no survey has explained."),
		  0.f, 12200.f },
		{ TEXT("Site_Lantern_Grove"), TEXT("Lantern Grove"),
		  TEXT("The trees here carry pale nodules that brighten as dusk falls. A cut nodule keeps glowing for days, and the grazers will not graze beneath these boughs at all."),
		  320.f, 6500.f },
		{ TEXT("Site_Tidefall_Grotto"), TEXT("Tidefall Grotto"),
		  TEXT("A collapsed sinkhole that breathes cool air. On the far wall fossil ripples mark a shoreline where there has been no standing water for an age."),
		  170.f, 19000.f },
	};

	int32 SpawnedSiteCount = 0;
	for (const FLFSiteSeed& Seed : SiteSeeds)
	{
		const float Rad = FMath::DegreesToRadians(Seed.BearingDeg);
		const FVector Pos(FMath::Cos(Rad) * Seed.RadiusCm, FMath::Sin(Rad) * Seed.RadiusCm, 110.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALFDiscoverySite* Site = World->SpawnActor<ALFDiscoverySite>(ALFDiscoverySite::StaticClass(),
			FTransform(FRotator(0.f, Seed.BearingDeg, 0.f), Pos, FVector::OneVector), Params);
		if (Site)
		{
			Site->SiteId = FName(Seed.Id);
			Site->DisplayName = FText::FromString(Seed.Name);
			Site->Lore = FText::FromString(Seed.Lore);
			SetSpawnedLabel(Site, FString::Printf(TEXT("LF_Site_%s"), Seed.Id));

			const FString SiteKey(Seed.Id);
			const FVector Ground(FMath::Cos(Rad) * Seed.RadiusCm, FMath::Sin(Rad) * Seed.RadiusCm, 0.f);
			if (SiteKey == TEXT("Site_Ruin_Spire"))
			{
				for (int32 k = 0; k < 3; ++k)
				{
					const float A = 2.1f * k + 0.4f;
					const FVector Off(FMath::Cos(A) * 260.f, FMath::Sin(A) * 260.f, 0.f);
					const float S = 0.85f + 0.18f * k;
					SpawnBlock(PillarMesh, KeepAuthoredMaterials,
						FTransform(FRotator(0.f, Seed.BearingDeg + 37.f * k, 0.f),
							Ground + Off + FVector(0.f, 0.f, -3.f), FVector(S)));
				}
			}
			else if (SiteKey == TEXT("Site_Choir_Ruins"))
			{
				for (int32 k = 0; k < 9; ++k)
				{
					const float A = 2.f * PI * k / 9.f;
					const FVector Off(FMath::Cos(A) * 700.f, FMath::Sin(A) * 700.f, 0.f);
					const float S = 0.75f + 0.08f * (k % 4);
					SpawnBlock(PillarMesh, KeepAuthoredMaterials,
						FTransform(FRotator(0.f, Seed.BearingDeg + 41.f * k, 0.f),
							Ground + Off + FVector(0.f, 0.f, -3.f), FVector(S)));
				}
			}
			else if (SiteKey == TEXT("Site_Quiet_Monolith"))
			{
				SpawnBlock(MonolithMesh, KeepAuthoredMaterials,
					FTransform(FRotator(0.f, Seed.BearingDeg, 0.f),
						Ground + FVector(260.f, 0.f, -4.f), FVector(1.f)));
			}
			else if (SiteKey == TEXT("Site_Obsidian_Arch"))
			{
				for (int32 k = -1; k <= 1; k += 2)
				{
					SpawnBlock(MonolithMesh, KeepAuthoredMaterials,
						FTransform(FRotator(0.f, Seed.BearingDeg + 20.f, 0.f),
							Ground + FVector(0.f, k * 420.f, -4.f), FVector(1.05f)));
				}
			}

			++SpawnedSiteCount;
		}
	}

	{
		const FVector HerdCentre = RandomGroundPoint(Stream, 2600.f, 4200.f);
		for (int32 i = 0; i < 4; ++i)
		{
			const float OffsetAngle = Stream.FRandRange(0.f, 2.f * PI);
			const float OffsetRadius = Stream.FRandRange(250.f, 700.f);
			const FVector Pos = HerdCentre + FVector(FMath::Cos(OffsetAngle) * OffsetRadius, FMath::Sin(OffsetAngle) * OffsetRadius, 0.f) + FVector(0.f, 0.f, 125.f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ALFGrazer* Grazer = World->SpawnActor<ALFGrazer>(ALFGrazer::StaticClass(), FTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Pos, FVector::OneVector), Params))
			{
				SetSpawnedLabel(Grazer, FString::Printf(TEXT("LF_Grazer_%02d"), i));
			}
		}
	}
	{
		const FVector Pos = RandomGroundPoint(Stream, 7500.f, 9000.f) + FVector(0.f, 0.f, 125.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ALFPredator* Predator = World->SpawnActor<ALFPredator>(ALFPredator::StaticClass(), FTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Pos, FVector::OneVector), Params))
		{
			SetSpawnedLabel(Predator, TEXT("LF_Predator_00"));
		}
	}

	UE_LOG(LogLFWorld, Display, TEXT("LFBlockoutGenerator: landing basin spawned (seed 1337) + ecological HISM scenery + workbench + creatures; %d discovery sites."), SpawnedSiteCount);
}

void ALFBlockoutGenerator::SpawnBlock(const FString& MeshPath, const FString& MaterialPath, const FTransform& Transform, bool bEnableCollision)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath);
	if (!Mesh)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, Params))
	{
		Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
		if (!MaterialPath.IsEmpty())
		{
			if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *MaterialPath))
			{
				Actor->GetStaticMeshComponent()->SetMaterial(0, Mat);
			}
		}
		SetSpawnedLabel(Actor, TEXT("LF_Blockout"));
		Actor->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		if (!bEnableCollision)
		{
			Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

FVector ALFBlockoutGenerator::RandomGroundPoint(FRandomStream& Stream, float MinRadiusCm, float MaxRadiusCm) const
{
	const float Angle = Stream.FRandRange(0.f, 360.f) * (PI / 180.f);
	const float Radius = Stream.FRandRange(MinRadiusCm, MaxRadiusCm);
	return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
}
