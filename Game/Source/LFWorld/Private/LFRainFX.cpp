#include "LFRainFX.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const int32 NumDrops = 420;
	// Half-extents of the rain volume around the camera (wide, taller above than below).
	const FVector HalfXY(900.f, 900.f, 0.f);
	const float BelowCam = 180.f;
	const float AboveCam = 720.f;
	// Rain falls mostly straight down with a light wind drift.
	const FVector RainDrift(70.f, 28.f, 0.f);
}

ALFRainFX::ALFRainFX()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorEnableCollision(false);

	ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RainStreaks"));
	RootComponent = ISM;
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetCastShadow(false);
	ISM->bReceivesDecals = false;
	ISM->SetCanEverAffectNavigation(false);
}

void ALFRainFX::BeginPlay()
{
	Super::BeginPlay();
	SetActorHiddenInGame(true); // DayCycle (tag LF_Rain) unhides during a shower

	if (!ISM)
	{
		return;
	}
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_RainStreak")))
	{
		ISM->SetStaticMesh(Mesh);
	}
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Rain_Tex")))
	{
		ISM->SetMaterial(0, Mat);
	}

	FRandomStream Stream(5151);
	Drops.Reserve(NumDrops);
	for (int32 i = 0; i < NumDrops; ++i)
	{
		FDrop D;
		D.Pos = FVector(Stream.FRandRange(-HalfXY.X, HalfXY.X),
			Stream.FRandRange(-HalfXY.Y, HalfXY.Y),
			Stream.FRandRange(-BelowCam, AboveCam));
		D.Rot = FRotator(Stream.FRandRange(-4.f, 4.f), Stream.FRandRange(0.f, 360.f),
			Stream.FRandRange(-4.f, 4.f));
		D.Scale = Stream.FRandRange(0.7f, 1.4f);
		D.FallSpeed = Stream.FRandRange(1100.f, 1700.f);
		Drops.Add(D);
		ISM->AddInstance(FTransform(D.Rot, D.Pos, FVector(D.Scale)), true);
	}
}

void ALFRainFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsHidden() || !ISM || Drops.Num() == 0)
	{
		return; // hidden when it is not raining: keep the cost at zero
	}

	FVector Center = FVector::ZeroVector;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			Center = PC->PlayerCameraManager->GetCameraLocation();
		}
	}
	const float ZLo = Center.Z - BelowCam;
	const float ZSpan = BelowCam + AboveCam;

	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		FDrop& D = Drops[i];
		D.Pos += FVector(RainDrift.X, RainDrift.Y, -D.FallSpeed) * DeltaSeconds;

		// Wrap in the camera-following volume: X/Y on a rectangle, Z from top back to the top span.
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const float Half = Axis == 0 ? HalfXY.X : HalfXY.Y;
			const float Lo = Center[Axis] - Half;
			float Rel = FMath::Fmod(D.Pos[Axis] - Lo, 2.f * Half);
			if (Rel < 0.f)
			{
				Rel += 2.f * Half;
			}
			D.Pos[Axis] = Lo + Rel;
		}
		float RelZ = FMath::Fmod(D.Pos.Z - ZLo, ZSpan);
		if (RelZ < 0.f)
		{
			RelZ += ZSpan;
		}
		D.Pos.Z = ZLo + RelZ;

		ISM->UpdateInstanceTransform(i, FTransform(D.Rot, D.Pos, FVector(D.Scale)), true, false, true);
	}
	ISM->MarkRenderStateDirty();
}
