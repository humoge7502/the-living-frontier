#include "LFPredator.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ALFPredator::ALFPredator()
{
	bIsPredator = true;
	WanderSpeed = 250.f;
	ChaseSpeed = 640.f;
	SenseRadiusCm = 1150.f;
	HomeRadiusCm = 4200.f;
	// Authored art (Art/Source/generate_assets.py). This mesh is ~85cm long / ~74cm tall.
	SpeciesMeshPath = FName(TEXT("/Game/Art/Meshes/SM_Predator.SM_Predator"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CubeMesh.Object);
		HeadMesh->SetStaticMesh(CubeMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Game/Materials/M_Predator"));
	if (Mat.Succeeded())
	{
		BodyMesh->SetMaterial(0, Mat.Object);
		HeadMesh->SetMaterial(0, Mat.Object);
	}
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -25.f));
	BodyMesh->SetRelativeScale3D(FVector(1.5f, 0.75f, 0.85f));
	HeadMesh->SetRelativeLocation(FVector(110.f, 0.f, -55.f));
	HeadMesh->SetRelativeScale3D(FVector(0.65f, 0.55f, 0.5f));
}
