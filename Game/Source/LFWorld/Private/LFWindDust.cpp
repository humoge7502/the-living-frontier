#include "LFWindDust.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const int32 NumMotes = 90;
	const FVector HalfBox(1800.f, 1800.f, 520.f);
	const FVector Wind(95.f, 32.f, 0.f);
}

ALFWindDust::ALFWindDust()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorEnableCollision(false);

	ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("DustMotes"));
	RootComponent = ISM;
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetCastShadow(false);
	ISM->bReceivesDecals = false;
	ISM->SetCanEverAffectNavigation(false);
}

void ALFWindDust::BeginPlay()
{
	Super::BeginPlay();
	if (!ISM)
	{
		return;
	}
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_DustMote")))
	{
		ISM->SetStaticMesh(Mesh);
	}
	if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Dust_Tex")))
	{
		ISM->SetMaterial(0, Mat);
	}

	FRandomStream Stream(4242);
	Motes.Reserve(NumMotes);
	for (int32 i = 0; i < NumMotes; ++i)
	{
		FMote M;
		M.Pos = FVector(Stream.FRandRange(-HalfBox.X, HalfBox.X),
			Stream.FRandRange(-HalfBox.Y, HalfBox.Y),
			Stream.FRandRange(40.f, 2.f * HalfBox.Z));
		M.Rot = FRotator(Stream.FRandRange(-30.f, 30.f), Stream.FRandRange(0.f, 360.f),
			Stream.FRandRange(-30.f, 30.f));
		M.Scale = Stream.FRandRange(0.45f, 0.95f);
		M.SpeedScale = Stream.FRandRange(0.6f, 1.4f);
		M.Phase = Stream.FRandRange(0.f, 6.28f);
		Motes.Add(M);
		ISM->AddInstance(FTransform(M.Rot, M.Pos, FVector(M.Scale)), true);
	}
	UE_LOG(LogTemp, Display, TEXT("LFWindDust active: %d motes"), Motes.Num());
}

void ALFWindDust::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!ISM || Motes.Num() == 0)
	{
		return;
	}
	Elapsed += DeltaSeconds;

	FVector Center = FVector::ZeroVector;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			Center = PC->PlayerCameraManager->GetCameraLocation();
		}
	}

	const float Gust = 0.70f + 0.60f * (0.5f + 0.5f * FMath::Sin(Elapsed * 0.21f));
	for (int32 i = 0; i < Motes.Num(); ++i)
	{
		FMote& M = Motes[i];
		const float Bob = FMath::Sin(Elapsed * 0.9f + M.Phase) * 16.f;
		M.Pos += (Wind * (M.SpeedScale * Gust) + FVector(0.f, 0.f, Bob)) * DeltaSeconds;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const float Lo = Center[Axis] - HalfBox[Axis] + (Axis == 2 ? 80.f : 0.f);
			const float Span = 2.f * HalfBox[Axis];
			float Rel = FMath::Fmod(M.Pos[Axis] - Lo, Span);
			if (Rel < 0.f)
			{
				Rel += Span;
			}
			M.Pos[Axis] = Lo + Rel;
		}
		ISM->UpdateInstanceTransform(i, FTransform(M.Rot, M.Pos, FVector(M.Scale)), true, false, true);
	}
	ISM->MarkRenderStateDirty();
}
