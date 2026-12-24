#include "LivingFrontierCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "LFResourceNode.h"
#include "LFWorkbench.h"
#include "UObject/ConstructorHelpers.h"

ALivingFrontierCharacter::ALivingFrontierCharacter()
{
	// Phase 2 prep: replicated pawn (dedicated-server target builds; listen/dedicated sessions next).
	SetReplicates(true);
	SetReplicateMovement(true);

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	// Placeholder blockout body (engine basic-shape cube). TODO(Phase 1 art): real character mesh.
	UStaticMeshComponent* BlockoutMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockoutMesh"));
	BlockoutMesh->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		BlockoutMesh->SetStaticMesh(CubeMesh.Object);
	}
	BlockoutMesh->SetRelativeLocation(FVector(0.f, 0.f, -92.f));
	BlockoutMesh->SetRelativeScale3D(FVector(0.72f, 0.72f, 1.86f));
	BlockoutMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = WalkSpeed;
	Movement->JumpZVelocity = 420.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	CameraBoom->TargetArmLength = 450.f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
}

void ALivingFrontierCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ALivingFrontierCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ALivingFrontierCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ALivingFrontierCharacter::TurnAtRate);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ALivingFrontierCharacter::LookUpAtRate);

	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ACharacter::Jump);
	PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ACharacter::StopJumping);
	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &ALivingFrontierCharacter::BeginSprint);
	PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &ALivingFrontierCharacter::EndSprint);
	PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &ALivingFrontierCharacter::Interact);
}

void ALivingFrontierCharacter::MoveForward(float Value)
{
	if (Value != 0.f && GetController())
	{
		const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
		const FVector Forward = YawRotation.Vector();
		AddMovementInput(Forward, Value);
	}
}

void ALivingFrontierCharacter::MoveRight(float Value)
{
	if (Value != 0.f && GetController())
	{
		const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
		const FVector Right = FRotationMatrix(YawRotation).GetScaledAxis(EAxis::Y);
		AddMovementInput(Right, Value);
	}
}

void ALivingFrontierCharacter::TurnAtRate(float Value)
{
	AddControllerYawInput(Value * 2.2f);
}

void ALivingFrontierCharacter::LookUpAtRate(float Value)
{
	AddControllerPitchInput(Value * 2.2f);
}

void ALivingFrontierCharacter::BeginSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void ALivingFrontierCharacter::EndSprint()
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

AActor* ALivingFrontierCharacter::TraceInteractTarget() const
{
	if (!FollowCamera || !GetWorld())
	{
		return nullptr;
	}

	const FVector Start = FollowCamera->GetComponentLocation();
	const FVector End = Start + FollowCamera->GetComponentRotation().Vector() * InteractRangeCm;

	FHitResult Hit;
	const FCollisionQueryParams Params(FName(TEXT("InteractTrace")), false, this);
	return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.GetActor() : nullptr;
}

void ALivingFrontierCharacter::Interact()
{
	AActor* Target = TraceInteractTarget();
	if (ALFResourceNode* Node = Cast<ALFResourceNode>(Target))
	{
		Node->Harvest(this);
	}
	else if (ALFWorkbench* Bench = Cast<ALFWorkbench>(Target))
	{
		Bench->TryCraftScanner(this);
	}
}

void ALivingFrontierCharacter::AddResource(FName ResourceId, int32 Count)
{
	if (Count == 0)
	{
		return;
	}
	const int32 NewTotal = Inventory.FindOrAdd(ResourceId) + Count;
	Inventory[ResourceId] = FMath::Max(0, NewTotal);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green,
			FString::Printf(TEXT("Collected %s x%d (total %d)"), *ResourceId.ToString(), Count, FMath::Max(0, NewTotal)));
	}
}

int32 ALivingFrontierCharacter::GetResourceCount(FName ResourceId) const
{
	const int32* Found = Inventory.Find(ResourceId);
	return Found ? *Found : 0;
}

bool ALivingFrontierCharacter::RemoveResource(FName ResourceId, int32 Count)
{
	if (Count <= 0 || GetResourceCount(ResourceId) < Count)
	{
		return false;
	}
	Inventory[ResourceId] -= Count;
	return true;
}

void ALivingFrontierCharacter::GrantScanner()
{
	bHasScanner = true;
	InteractRangeCm = 650.f;
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Cyan, TEXT("Survey Scanner online: interact range extended."));
	}
}
