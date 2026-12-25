#include "LFBlockoutGenerator.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "LFResourceNode.h"
#include "LFWorkbench.h"
#include "LFGrazer.h"
#include "LFPredator.h"
#include "LFWorld.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* GroundMesh = TEXT("/Engine/BasicShapes/Cube");
	const TCHAR* RockMesh = TEXT("/Engine/BasicShapes/Sphere");
	const TCHAR* TrunkMesh = TEXT("/Engine/BasicShapes/Cylinder");
	const TCHAR* CanopyMesh = TEXT("/Engine/BasicShapes/Cone");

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

	const TCHAR* GroundMat = TEXT("/Game/Materials/M_Ground");
	const TCHAR* RockMat = TEXT("/Game/Materials/M_Rock");
	const TCHAR* TrunkMat = TEXT("/Game/Materials/M_Trunk");
	const TCHAR* CanopyMat = TEXT("/Game/Materials/M_Canopy");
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

	// Ground slab: 400m x 400m, top surface at Z=0.
	SpawnBlock(GroundMesh, GroundMat,
		FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -100.f), FVector(400.f, 400.f, 2.f)));

	// Rocks: flattened spheres with random yaw/scale.
	for (int32 i = 0; i < 70; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 1200.f, 18000.f);
		const float S = Stream.FRandRange(1.5f, 6.f);
		const FVector Loc = Pos + FVector(0.f, 0.f, 40.f * S);
		const FRotator Rot(0.f, Stream.FRandRange(0.f, 360.f), 0.f);
		const FVector Scale(S, S * Stream.FRandRange(0.7f, 1.3f), S * 0.55f);
		const FTransform T = FTransform(Rot, Loc, Scale);
		SpawnBlock(RockMesh, RockMat, T);
	}

	// Trees: cylinder trunk + cone canopy.
	for (int32 i = 0; i < 90; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 1500.f, 18500.f);
		const float H = Stream.FRandRange(5.f, 9.f);
		const float Yaw = Stream.FRandRange(0.f, 360.f);
		const FRotator Rot(0.f, Yaw, 0.f);
		const FTransform TrunkT = FTransform(Rot, Pos + FVector(0.f, 0.f, 50.f * H), FVector(0.55f, 0.55f, H));
		SpawnBlock(TrunkMesh, TrunkMat, TrunkT);
		const FTransform CanopyT = FTransform(Rot, Pos + FVector(0.f, 0.f, 100.f * H + 220.f), FVector(3.2f, 3.2f, 4.2f));
		SpawnBlock(CanopyMesh, CanopyMat, CanopyT);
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
		const FTransform BenchT = FTransform(FRotator(0.f, 180.f, 0.f), FVector(420.f, 0.f, 55.f), FVector::OneVector);
		if (ALFWorkbench* Bench = World->SpawnActor<ALFWorkbench>(ALFWorkbench::StaticClass(), BenchT, Params))
		{
			SetSpawnedLabel(Bench, TEXT("LF_Workbench"));
		}
	}

	// Creatures: passive grazers near the basin, one predator deeper out.
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector Pos = RandomGroundPoint(Stream, 2500.f, 7000.f) + FVector(0.f, 0.f, 125.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ALFGrazer* Grazer = World->SpawnActor<ALFGrazer>(ALFGrazer::StaticClass(), FTransform(FRotator(0.f, Stream.FRandRange(0.f, 360.f), 0.f), Pos, FVector::OneVector), Params))
		{
			SetSpawnedLabel(Grazer, FString::Printf(TEXT("LF_Grazer_%02d"), i));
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

	UE_LOG(LogLFWorld, Display, TEXT("LFBlockoutGenerator: landing basin spawned (seed 1337) + workbench + creatures."));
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
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *MaterialPath))
		{
			Actor->GetStaticMeshComponent()->SetMaterial(0, Mat);
		}
		SetSpawnedLabel(Actor, TEXT("LF_Blockout"));
	}
	// Collision stays off for blockout scenery in Phase 1 (character walks the flat basin);
	// resource nodes keep their own pawn/visibility collision.
}

FVector ALFBlockoutGenerator::RandomGroundPoint(FRandomStream& Stream, float MinRadiusCm, float MaxRadiusCm) const
{
	const float Angle = Stream.FRandRange(0.f, 360.f) * (PI / 180.f);
	const float Radius = Stream.FRandRange(MinRadiusCm, MaxRadiusCm);
	return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
}
