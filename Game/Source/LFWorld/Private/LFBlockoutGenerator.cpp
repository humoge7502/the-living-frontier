#include "LFBlockoutGenerator.h"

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
	// Authored scenery (Art/Source/generate_assets.py) replaces the Phase 1 primitives. These
	// meshes are authored at real size, so the scale ranges in BeginPlay are ~0.5-2.0x rather
	// than the 1.5-9x the basic shapes needed to read at the same distance.
	const TCHAR* RockMesh = TEXT("/Game/Art/Meshes/SM_Rock");
	const TCHAR* TreeMesh = TEXT("/Game/Art/Meshes/SM_AlienTree");

	/** Actor labels are editor-only (AActor::SetActorLabel lives behind WITH_EDITOR). */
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

	// Empty override: the authored rock/tree meshes carry their own materials from the FBX,
	// and forcing the old flat M_Rock/M_Trunk over slot 0 would throw that detail away.
	// SpawnBlock() skips the override when the path does not resolve, so "" is the signal.
	const TCHAR* KeepAuthoredMaterials = TEXT("");
}

ALFBlockoutGenerator::ALFBlockoutGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);
}

void ALFBlockoutGenerator::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The basin is server-built and replicated to clients. Without this gate every client
	// spawns its own unowned copy (observed 2026-12-25: duplicate creatures on the client).
	if (!HasAuthority())
	{
		return;
	}

	FRandomStream Stream(1337); // deterministic basin layout for reproducible playtests

	// Ground: the flat 400 m blockout slab was replaced by the authored SM_BasinTerrain
	// heightfield placed in LandingBasin (flat Z=0 out to r=205 m so every gameplay position
	// stays valid, crater rim beyond it to close the horizon). Terrain collision is
	// complex-as-simple on the asset, built by Art/Source/import_assets.py.
	//
	// Spawn pad: the 12.8 MB terrain mesh's collision bulk data streams in asynchronously on a
	// cooked build, so for the first ~2 s of a session the basin floor has no collision yet
	// (observed 2026-12-30: the pawn fell from Z=250 to Z=-2388 and was recovered once the
	// bulk data arrived). A hidden 40 m slab under the landing site - top surface at Z=0,
	// exactly the terrain floor plane, visibility ignored - holds spawn until the terrain
	// collider is resident. Pawn-only: it never occludes interaction traces.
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

	// Rocks: authored boulders (~2m wide) with random yaw and size. Non-uniform Y scale and
	// varying yaw stop the seven-blade silhouette reading as a repeated stamp.
	for (int32 i = 0; i < 70; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 1200.f, 18000.f);
		const float S = Stream.FRandRange(0.5f, 1.8f);
		const FRotator Rot(0.f, Stream.FRandRange(0.f, 360.f), 0.f);
		// Origin is at the mesh's base, so no vertical offset is needed to sit on the ground.
		const FVector Loc = Pos + FVector(0.f, 0.f, -8.f * S); // sink slightly so no visible gap
		const FVector Scale(S, S * Stream.FRandRange(0.75f, 1.25f), S * Stream.FRandRange(0.7f, 1.15f));
		SpawnBlock(RockMesh, KeepAuthoredMaterials, FTransform(Rot, Loc, Scale));
	}

	// Trees: one authored mesh (~3.5m tall) carrying its own trunk and canopy materials.
	for (int32 i = 0; i < 90; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 1500.f, 18500.f);
		const float S = Stream.FRandRange(0.7f, 1.5f);
		const FRotator Rot(0.f, Stream.FRandRange(0.f, 360.f), 0.f);
		const FVector Loc = Pos + FVector(0.f, 0.f, -10.f * S);
		SpawnBlock(TreeMesh, KeepAuthoredMaterials, FTransform(Rot, Loc, FVector(S)));
	}

	// Harvestable ferrite crystal nodes (the Phase 1 gather verb target).
	for (int32 i = 0; i < 26; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 900.f, 14000.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALFResourceNode* Node = World->SpawnActor<ALFResourceNode>(ALFResourceNode::StaticClass(),
			FTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Pos + FVector(0.f, 0.f, 130.f), FVector::OneVector), Params);
		if (Node)
		{
			SetSpawnedLabel(Node, FString::Printf(TEXT("LF_Ferrite_%02d"), i));
		}
	}

	// Workbench near spawn: craft the Survey Scanner from 3x FerriteShard.
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Rest on the terrain (authored meshes have their origin at the base; the old blockout
	// Z=55 lifted both the bench and the kiosks 55 cm off the ground).
		const FTransform BenchT = FTransform(FRotator(0.f, 180.f, 0.f), FVector(420.f, 0.f, 0.f), FVector::OneVector);
	// Frontier Supply Terminal beside the workbench: the basin's first currency sink. One Field
	// Medkit costs 30 credits (the price lives on the actor; the server charges it). Placed clear
	// of the bench (y +180) so the aim trace picks the one the player is looking at.
	{
		FActorSpawnParameters VendorParams;
		VendorParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform VendorT = FTransform(FRotator(0.f, 180.f, 0.f), FVector(420.f, 180.f, 0.f), FVector::OneVector);
		if (ALFVendorTerminal* Vendor = World->SpawnActor<ALFVendorTerminal>(ALFVendorTerminal::StaticClass(), VendorT, VendorParams))
		{
			SetSpawnedLabel(Vendor, TEXT("LF_Vendor"));

			// Second kiosk on the other side of the workbench: a Ferrite cache (5 Ferrite Shard for 20
			// credits). Same actor class; bSellsFerrite selects the item (replicated for the HUD prompt).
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


	// Discovery sites: the scan verb's targets. Placed at authored bearings and radii so the
	// basin always has chartable points of interest in a deterministic order (seed 1337), which
	// keeps a saved journal meaningful across restarts and across machines.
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
		// T-250: three more authored sites, same voice and basin flat zone (r <= 205 m).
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
			// Assigned after spawn: SiteId is what the persisted journal stores, so it must be
			// the stable authored id and never a generated actor name.
			Site->SiteId = FName(Seed.Id);
			Site->DisplayName = FText::FromString(Seed.Name);
			Site->Lore = FText::FromString(Seed.Lore);
			SetSpawnedLabel(Site, FString::Printf(TEXT("LF_Site_%s"), Seed.Id));
			++SpawnedSiteCount;
		}
	}

	// Creatures: a grazer herd near the basin, one predator deeper out. The grazers share a herd
	// centre (within HerdAlarmRadiusCm of each other) instead of being scattered over the whole
	// 2500-7000 band, so they graze together and a herd alarm can actually reach a herd-mate.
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

	UE_LOG(LogLFWorld, Display, TEXT("LFBlockoutGenerator: landing basin spawned (seed 1337) + workbench + creatures; %d discovery sites."), SpawnedSiteCount);
}

void ALFBlockoutGenerator::SpawnBlock(const FString& MeshPath, const FString& MaterialPath, const FTransform& Transform)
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
		// A blank path means "keep the mesh's authored materials"; LoadObject("") would only log
		// a resolution warning for no benefit.
		if (!MaterialPath.IsEmpty())
		{
			if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *MaterialPath))
			{
				Actor->GetStaticMeshComponent()->SetMaterial(0, Mat);
			}
		}
		SetSpawnedLabel(Actor, TEXT("LF_Blockout"));

		// Blockout scenery is solid to pawns (you cannot walk through a boulder) but it must not
		// occlude interaction traces. TraceInteractTarget uses ECC_Visibility, and a decorative
		// rock standing in front of a deposit swallowed the trace: the server re-trace resolved
		// 'StaticMeshActor_...' instead of the LFResourceNode, so the client's ServerInteract
		// harvested nothing and the RPC probe reported a broken RPC path that was in fact a
		// visibility collision problem (KI-008). This is the behaviour the old comment below
		// claimed to have ("collision stays off") without any code enforcing it.
		Actor->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}
	// Resource nodes keep their own pawn/visibility collision; scenery only ignores visibility.
}

FVector ALFBlockoutGenerator::RandomGroundPoint(FRandomStream& Stream, float MinRadiusCm, float MaxRadiusCm) const
{
	const float Angle = Stream.FRandRange(0.f, 360.f) * (PI / 180.f);
	const float Radius = Stream.FRandRange(MinRadiusCm, MaxRadiusCm);
	return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
}
