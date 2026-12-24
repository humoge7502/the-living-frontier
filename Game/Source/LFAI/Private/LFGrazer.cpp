#include "LFGrazer.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ALFGrazer::ALFGrazer()
{
	bIsPredator = false;
	WanderSpeed = 170.f;
	FleeSpeed = 540.f;
	SenseRadiusCm = 650.f;
	HomeRadiusCm = 2800.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CubeMesh.Object);
		HeadMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/Materials/M_Grazer"));
	if (Mat.Succeeded())
	{
		BodyMesh->SetMaterial(0, Mat.Object);
		HeadMesh->SetMaterial(0, Mat.Object);
	}
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	BodyMesh->SetRelativeScale3D(FVector(1.15f, 0.8f, 0.95f));
	HeadMesh->SetRelativeLocation(FVector(85.f, 0.f, -45.f));
	HeadMesh->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.55f));
}
