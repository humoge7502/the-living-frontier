#include "LivingFrontierCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LFAutoTestReporter.h"
#include "LFChatRelay.h"
#include "LFClientSettings.h"
#include "LFDiscoverySite.h"
#include "LFGameHUDWidget.h"
#include "LFGameplay.h"
#include "LFLandingHUD.h"
#include "LFPersistenceComponent.h"
#include "LFMissionComponent.h"
#include "LFResourceNode.h"
#include "LFStructure.h"
#include "LFWorkbench.h"
#include "LFVendorTerminal.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ALivingFrontierCharacter::ALivingFrontierCharacter()
{
	// Needed for the out-of-world recovery check in Tick() (KI-024). The interval gate inside
	// Tick keeps the cost negligible: one transform comparison per half second on the server.
	PrimaryActorTick.bCanEverTick = true;

	// Phase 2: replicated pawn with server-authoritative inventory/scanner (listen and dedicated).
	// Direct flag assignment â€” SetReplicates() on the CDO warns at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(true);

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	// Placeholder blockout body (engine basic-shape cube). TODO(Phase 1 art): real character mesh.
	UStaticMeshComponent* BlockoutMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockoutMesh"));
	BlockoutMesh->SetupAttachment(RootComponent);
	ExplorerBodyMesh = BlockoutMesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ExplorerMesh(TEXT("/Game/Art/Meshes/SM_Explorer"));
	if (ExplorerMesh.Succeeded())
	{
		BlockoutMesh->SetStaticMesh(ExplorerMesh.Object);
		BodyBaseZ = -96.f;
		BodyBaseScale = FVector::OneVector;
		BlockoutMesh->SetRelativeLocation(FVector(0.f, 0.f, BodyBaseZ));
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
		if (CubeMesh.Succeeded())
		{
			BlockoutMesh->SetStaticMesh(CubeMesh.Object);
			BodyBaseZ = -92.f;
			BodyBaseScale = FVector(0.72f, 0.72f, 1.86f);
			BlockoutMesh->SetRelativeLocation(FVector(0.f, 0.f, BodyBaseZ));
			BlockoutMesh->SetRelativeScale3D(BodyBaseScale);
		}
	}
	BlockoutMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = WalkSpeed;
	// Crouch (LeftControl): ACharacter::Crouch refuses to work unless the movement component
	// allows it; NavAgentProps is where UCharacterMovementComponent reads the flag.
	Movement->NavAgentProps.bCanCrouch = true;
	Movement->JumpZVelocity = 420.f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
	CameraBoom->TargetArmLength = 410.f;
	CameraBoom->SocketOffset = FVector(0.f, 44.f, 18.f);
	CameraBoom->ProbeSize = 14.f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;
	CameraBoom->CameraLagMaxDistance = 40.f;
	CameraBoom->bEnableCameraRotationLag = true;
	CameraBoom->CameraRotationLagSpeed = 14.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = 78.f;

	// Server-authoritative save/load (Backend/nakama). Inert on clients and when disabled.
	PersistenceComponent = CreateDefaultSubobject<ULFPersistenceComponent>(TEXT("Persistence"));

	// Server-authoritative mission chain: reads this character's replicated progress and grants
	// one-time credit/XP rewards. Inert on clients.
	MissionComponent = CreateDefaultSubobject<ULFMissionComponent>(TEXT("Missions"));
}

void ALivingFrontierCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALivingFrontierCharacter, Inventory);
	DOREPLIFETIME(ALivingFrontierCharacter, bHasScanner);
	DOREPLIFETIME(ALivingFrontierCharacter, Credits);
	DOREPLIFETIME(ALivingFrontierCharacter, Level);
	DOREPLIFETIME(ALivingFrontierCharacter, Xp);
	DOREPLIFETIME(ALivingFrontierCharacter, Health);
	DOREPLIFETIME(ALivingFrontierCharacter, RespawnCount);
	DOREPLIFETIME(ALivingFrontierCharacter, LastRespawnKind);
	DOREPLIFETIME(ALivingFrontierCharacter, Stamina);
	DOREPLIFETIME(ALivingFrontierCharacter, Discoveries);
	DOREPLIFETIME(ALivingFrontierCharacter, CompletedMissions);
}

void ALivingFrontierCharacter::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogLFGameplay, Log, TEXT("LF pawn spawn: '%s' at %s (authority=%d, local=%d)"),
		*GetName(), *GetActorLocation().ToCompactString(), HasAuthority() ? 1 : 0, IsLocallyControlled() ? 1 : 0);

	// Report which body mesh this pawn actually ended up with.
	//
	// The constructor chooses between the authored explorer mesh and a primitive cube fallback, and
	// both choices are silent: a cooked build that lost the asset would simply show a cube, which is
	// indistinguishable from intent in a screenshot. This line makes the difference observable in a
	// run log, so "the player is the authored mesh" is evidence rather than assumption.
	if (const UStaticMeshComponent* Body = FindComponentByClass<UStaticMeshComponent>())
	{
		const UStaticMesh* BodyMesh = Body->GetStaticMesh();
		UE_LOG(LogLFGameplay, Display, TEXT("LF BodyMesh: '%s' resolved to '%s' (%d tris)."),
			*Body->GetName(),
			BodyMesh ? *BodyMesh->GetName() : TEXT("NONE"),
			BodyMesh ? BodyMesh->GetNumTriangles(0) : 0);
	}

	// Local feedback sounds: the original synthesized set imported by
	// Art/Source/import_audio.py. Loaded by path so a missing asset degrades to
	// silence rather than a cook-time warning.
	ScanPingSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_ScanPing.S_ScanPing"));
	DeniedSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Denied.S_Denied"));
	FootstepSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Footstep.S_Footstep"));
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
	PlayerInputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &ALivingFrontierCharacter::OnCrouchPressed);
	PlayerInputComponent->BindAction(TEXT("Crouch"), IE_Released, this, &ALivingFrontierCharacter::OnCrouchReleased);
	PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed, this, &ALivingFrontierCharacter::Interact);
	PlayerInputComponent->BindAction(TEXT("Build"), IE_Pressed, this, &ALivingFrontierCharacter::BuildStructure);
	PlayerInputComponent->BindAction(TEXT("BuildBeacon"), IE_Pressed, this, &ALivingFrontierCharacter::BuildBeacon);
	PlayerInputComponent->BindAction(TEXT("Demolish"), IE_Pressed, this, &ALivingFrontierCharacter::DemolishStructure);
	PlayerInputComponent->BindAction(TEXT("Scan"), IE_Pressed, this, &ALivingFrontierCharacter::Scan);
	PlayerInputComponent->BindAction(TEXT("Journal"), IE_Pressed, this, &ALivingFrontierCharacter::ToggleJournal);
	PlayerInputComponent->BindAction(TEXT("UseMedkit"), IE_Pressed, this, &ALivingFrontierCharacter::RequestUseMedkit);
}

void ALivingFrontierCharacter::ToggleJournal()
{
	// Local-only UI: no RPC, because the journal it displays is already replicated to this client.
	// Guarding on locally controlled keeps a listen server from opening a second player's panel.
	if (!IsLocallyControlled())
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	if (ALFLandingHUD* HUD = Cast<ALFLandingHUD>(PC->GetHUD()))
	{
		if (ULFGameHUDWidget* Widget = HUD->GetHUDWidget())
		{
			Widget->ToggleArchive();
		}
	}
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
	// The base look speed (2.2) scaled by the local player's LookSensitivity setting
	// ([LFAccessibility] LookSensitivity; default 1.0 -> 2.2). Client-side presentation only.
	AddControllerYawInput(Value * FLFClientSettings::GetLookMultiplierFor(FLFClientSettings::GetLookSensitivity()));
}

void ALivingFrontierCharacter::LookUpAtRate(float Value)
{
	AddControllerPitchInput(Value * FLFClientSettings::GetLookMultiplierFor(FLFClientSettings::GetLookSensitivity()));
}

void ALivingFrontierCharacter::BeginSprint()
{
	// Need a little reserve to start a sprint, so a player who has drained it to zero cannot
	// keep stuttering short bursts by tapping the key.
	if (Stamina <= 1.f)
	{
		return;
	}
	bSprinting = true;
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;

	// KI-029: a remote client's input only runs on its own pawn, so the server's copy never saw
	// the sprint and never drained stamina. Tell the server; it validates against its reserve.
	if (!HasAuthority())
	{
		ServerSetSprinting(true);
	}
}

void ALivingFrontierCharacter::EndSprint()
{
	bSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	if (!HasAuthority())
	{
		ServerSetSprinting(false);
	}
}

void ALivingFrontierCharacter::OnCrouchPressed()
{
	// Hold-to-crouch. ACharacter::Crouch drives the CharacterMovementComponent, which sends the
	// held state to the server with the movement moves (no custom RPC needed) and restores the
	// previous speed on UnCrouch. Crouch speed is the component default (MaxWalkSpeedCrouched).
	Crouch();
	UE_LOG(LogLFGameplay, Log, TEXT("LF crouch: pressed crouched=%d halfHeight=%.0f"),
		GetCharacterMovement() && GetCharacterMovement()->IsCrouching() ? 1 : 0,
		GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f);
}

void ALivingFrontierCharacter::OnCrouchReleased()
{
	UnCrouch();
	UE_LOG(LogLFGameplay, Log, TEXT("LF crouch: released crouched=%d halfHeight=%.0f"),
		GetCharacterMovement() && GetCharacterMovement()->IsCrouching() ? 1 : 0,
		GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f);
}

AActor* ALivingFrontierCharacter::TraceInteractTarget() const
{
	if (!GetWorld())
	{
		return nullptr;
	}

	// Aim comes from the camera (that is where the player is looking), but the trace ORIGIN is the
	// pawn's eye point. Tracing from the camera made the interact range meaningless: the third-person
	// boom is 450cm long, so a 350cm trace starting at the camera ended ~100cm *behind* the player and
	// could never reach anything in front of them. Interaction was therefore impossible until the
	// Survey Scanner extended the range to 650cm - and the scanner itself has to be earned by
	// harvesting. That deadlock broke the core loop while the server-side self-check still "passed",
	// because that check calls TryInteractWith() directly and never runs this trace (KI-017).
	// The camera is a client-side presentation concept. Using it on the server for a *remote*
	// pawn would re-trace along a boom the server never drives, so the server's re-validation
	// would evaluate a different ray than the one the client actually sent. Restrict the camera
	// path to locally controlled pawns and use the eye view everywhere else.
	FVector Direction;
	if (FollowCamera && FollowCamera->IsActive() && IsLocallyControlled())
	{
		Direction = FollowCamera->GetComponentRotation().Vector();
	}
	else
	{
		FVector UnusedLocation;
		FRotator ViewRotation;
		GetActorEyesViewPoint(UnusedLocation, ViewRotation);
		Direction = ViewRotation.Vector();
	}

	FVector Start;
	FRotator EyeRotation;
	GetActorEyesViewPoint(Start, EyeRotation);

	const FVector End = Start + Direction * InteractRangeCm;

	FHitResult Hit;
	const FCollisionQueryParams Params(FName(TEXT("InteractTrace")), false, this);
	return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) ? Hit.GetActor() : nullptr;
}

void ALivingFrontierCharacter::Interact()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (HasAuthority())
	{
		TryInteractWith(TraceInteractTarget());
		return;
	}

	// Client: request the interaction; the server re-traces and validates range itself.
	ServerInteract();
}

bool ALivingFrontierCharacter::ServerInteract_Validate()
{
	return true;
}

void ALivingFrontierCharacter::ServerInteract_Implementation()
{
	// Diagnostics for the RPC probe (KI-008): log what the server-side re-trace actually resolved.
	// Without this the probe can only report "no harvest arrived", which is indistinguishable
	// between "the RPC never arrived" and "the RPC arrived but aimed at nothing".
	AActor* Target = TraceInteractTarget();
	UE_LOG(LogLFGameplay, Log, TEXT("LF ServerInteract: pawn '%s' at %s resolved target '%s' (%s)"),
		*GetName(),
		*GetActorLocation().ToCompactString(),
		Target ? *Target->GetName() : TEXT("none"),
		Target ? *Target->GetClass()->GetName() : TEXT("-"));
	TryInteractWith(Target);
}

bool ALivingFrontierCharacter::TryInteractWith(AActor* Target)
{
	if (!HasAuthority() || !Target)
	{
		return false;
	}


	// Server-side range re-validation: a client can neither choose the actor nor its own distance.
	const float MaxRange = InteractRangeCm + 150.f; // slack for interp/latency between poses
	if (FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > MaxRange)
	{
		return false;
	}

	if (ALFResourceNode* Node = Cast<ALFResourceNode>(Target))
	{
		const bool bHarvested = Node->Harvest(this);
		if (bHarvested)
		{
			// Dev harness only: the reporter exists solely under -lfautotest.
			if (ALFAutoTestReporter* Reporter = Cast<ALFAutoTestReporter>(
				UGameplayStatics::GetActorOfClass(GetWorld(), ALFAutoTestReporter::StaticClass())))
			{
				Reporter->RecordServerHarvest();
			}
		}
		return bHarvested;
	}
	if (ALFWorkbench* Bench = Cast<ALFWorkbench>(Target))
	{
		return Bench->TryCraftScanner(this);
	}
	if (ALFVendorTerminal* Vendor = Cast<ALFVendorTerminal>(Target))
	{
		return Vendor->TryBuy(this);
	}
	return false;
}

void ALivingFrontierCharacter::Scan()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (!bHasScanner)
	{
		if (GEngine && IsLocallyControlled())
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Orange,
				TEXT("No survey instrument. Craft the Survey Scanner at the workbench (3x Ferrite)."));
		}
		return;
	}

	// Local UX feedback only: the server still re-traces and decides whether the scan is accepted.
	// These messages exist because a scan that found nothing used to be completely silent, which
	// reads as a broken keypress rather than as "you are not aimed at a site".
	const ALFDiscoverySite* Aimed = Cast<ALFDiscoverySite>(TraceScannableTarget());
	if (!Aimed)
	{
		const float SfxVolume = FLFClientSettings::GetSfxVolume();
		if (DeniedSound && SfxVolume > 0.f)
		{
			UGameplayStatics::PlaySound2D(this, DeniedSound, SfxVolume);
		}
		if (GEngine && IsLocallyControlled())
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Silver,
				TEXT("Survey: nothing chartable in range."));
		}
		return;
	}
	if (HasDiscovered(Aimed->SiteId))
	{
		const float SfxVolume = FLFClientSettings::GetSfxVolume();
		if (DeniedSound && SfxVolume > 0.f)
		{
			UGameplayStatics::PlaySound2D(this, DeniedSound, SfxVolume);
		}
		if (GEngine && IsLocallyControlled())
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Silver,
				FString::Printf(TEXT("Survey: %s is already charted."), *Aimed->DisplayName.ToString()));
		}
		return;
	}

	// The scan itself has fired: a short ping, then the discovery chime plays later from the HUD
	// when the replicated journal actually grows (so the chime is tied to the real outcome).
	const float SfxVolume = FLFClientSettings::GetSfxVolume();
	if (ScanPingSound && SfxVolume > 0.f)
	{
		UGameplayStatics::PlaySound2D(this, ScanPingSound, SfxVolume);
	}

	if (HasAuthority())
	{
		TryScanTarget(TraceScannableTarget());
		return;
	}

	// Client: request the scan. The server re-traces and re-validates range, so a modified
	// client cannot name a site it is nowhere near.
	ServerScan();
}

bool ALivingFrontierCharacter::ServerScan_Validate()
{
	return true;
}

void ALivingFrontierCharacter::ServerScan_Implementation()
{
	AActor* Target = TraceScannableTarget();
	UE_LOG(LogLFGameplay, Log, TEXT("LF ServerScan: pawn '%s' resolved target '%s' (%s)"),
		*GetName(),
		Target ? *Target->GetName() : TEXT("none"),
		Target ? *Target->GetClass()->GetName() : TEXT("-"));
	TryScanTarget(Target);
}

AActor* ALivingFrontierCharacter::TraceScannableTarget() const
{
	if (!GetWorld())
	{
		return nullptr;
	}

	// Scanning reaches further than hand interaction: a survey instrument is the whole point, so
	// it uses the scanner range rather than InteractRangeCm. Direction and origin follow the same
	// rule as TraceInteractTarget (camera aim for locally controlled pawns, eyes otherwise) so the
	// server re-trace evaluates the ray the client actually sent.
	FVector Direction;
	if (FollowCamera && FollowCamera->IsActive() && IsLocallyControlled())
	{
		Direction = FollowCamera->GetComponentRotation().Vector();
	}
	else
	{
		FVector UnusedLocation;
		FRotator ViewRotation;
		GetActorEyesViewPoint(UnusedLocation, ViewRotation);
		Direction = ViewRotation.Vector();
	}

	FVector Start;
	FRotator EyeRotation;
	GetActorEyesViewPoint(Start, EyeRotation);

	const FVector End = Start + Direction * ScanRangeCm;

	FHitResult Hit;
	const FCollisionQueryParams Params(FName(TEXT("ScanTrace")), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		// Only a discovery site is scannable. Returning the raw hit keeps the caller honest: a
		// boulder in the way yields the boulder, and TryScanTarget rejects it, rather than
		// silently scanning whatever is behind cover.
		return Hit.GetActor();
	}
	return nullptr;
}

bool ALivingFrontierCharacter::TryScanTarget(AActor* Target)
{
	if (!HasAuthority() || !Target || !bHasScanner)
	{
		return false;
	}

	ALFDiscoverySite* Site = Cast<ALFDiscoverySite>(Target);
	if (!Site)
	{
		return false;
	}

	// Same defensive slack as harvesting: the server's copy of the pose can lag the client's by
	// an interpolation step, so the authoritative check is a little more generous than the cast.
	if (FVector::Dist(Site->GetActorLocation(), GetActorLocation()) > ScanRangeCm + 200.f)
	{
		return false;
	}

	return Site->Discover(this);
}

bool ALivingFrontierCharacter::RecordDiscovery(FName SiteId)
{
	if (!HasAuthority() || SiteId.IsNone())
	{
		return false;
	}

	const FString Id = SiteId.ToString();
	if (Discoveries.Contains(Id))
	{
		return false;
	}
	if (Discoveries.Num() >= MaxDiscoveries)
	{
		// Refuse rather than grow past the backend's ceiling: a journal that cannot be saved
		// would silently discard every other discovery the player earns afterwards.
		UE_LOG(LogLFGameplay, Warning,
			TEXT("Discovery journal full (%d); '%s' not recorded."), MaxDiscoveries, *Id);
		return false;
	}

	Discoveries.Add(Id);
	OnRep_Discoveries();
	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
	return true;
}

bool ALivingFrontierCharacter::HasDiscovered(FName SiteId) const
{
	return Discoveries.Contains(SiteId.ToString());
}

void ALivingFrontierCharacter::RestoreDiscoveries(const TArray<FString>& InDiscoveries)
{
	if (!HasAuthority())
	{
		return;
	}

	Discoveries.Reset();
	for (const FString& SiteId : InDiscoveries)
	{
		// Same guard as RecordDiscovery: a stored document is not trusted to be well formed just
		// because it came back from the backend. Skip anything that could never be a site id
		// rather than letting one bad row break the journal's invariants.
		if (SiteId.IsEmpty() || SiteId.Len() > 40 || Discoveries.Num() >= MaxDiscoveries)
		{
			continue;
		}
		bool bSafe = true;
		for (const TCHAR Ch : SiteId)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
			{
				bSafe = false;
				break;
			}
		}
		if (bSafe && !Discoveries.Contains(SiteId))
		{
			Discoveries.Add(SiteId);
		}
	}

	OnRep_Discoveries();
	UE_LOG(LogLFGameplay, Log, TEXT("LF restored %d discovery site(s) for %s"),
		Discoveries.Num(), *GetName());
}

void ALivingFrontierCharacter::OnRep_Discoveries()
{
	// The HUD polls GetDiscoveryCount(); this exists so client-side presentation (journal toast,
	// discovery chime) has a hook that only ever fires on a real server-driven change.
}

bool ALivingFrontierCharacter::HasCompletedMission(const FString& MissionId) const
{
	return CompletedMissions.Contains(MissionId);
}

bool ALivingFrontierCharacter::AddCompletedMission(const FString& MissionId)
{
	if (!HasAuthority() || MissionId.IsEmpty() || MissionId.Len() > 40
		|| CompletedMissions.Num() >= MaxMissions || CompletedMissions.Contains(MissionId))
	{
		return false;
	}
	for (const TCHAR Ch : MissionId)
	{
		if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
		{
			return false;
		}
	}
	CompletedMissions.Add(MissionId);
	OnRep_Missions();
	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
	return true;
}

void ALivingFrontierCharacter::RestoreMissions(const TArray<FString>& InMissions)
{
	if (!HasAuthority())
	{
		return;
	}
	CompletedMissions.Reset();
	for (const FString& MissionId : InMissions)
	{
		if (MissionId.IsEmpty() || MissionId.Len() > 40 || CompletedMissions.Num() >= MaxMissions)
		{
			continue;
		}
		bool bSafe = true;
		for (const TCHAR Ch : MissionId)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
			{
				bSafe = false;
				break;
			}
		}
		if (bSafe && !CompletedMissions.Contains(MissionId))
		{
			CompletedMissions.Add(MissionId);
		}
	}
	OnRep_Missions();
	UE_LOG(LogLFGameplay, Log, TEXT("LF restored %d completed mission(s) for %s"),
		CompletedMissions.Num(), *GetName());
}

void ALivingFrontierCharacter::OnRep_Missions()
{
	// UI polls GetCompletedMissions()/HasCompletedMission(); this is the client-side change hook.
}

void ALivingFrontierCharacter::DemolishStructure()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (HasAuthority())
	{
		TryDemolishTarget(TraceInteractTarget());
		return;
	}

	// Client: request the demolish. Like Interact, the server re-traces and re-validates so a
	// modified client cannot choose the building or claim someone else's ownership.
	ServerDemolish();
}

bool ALivingFrontierCharacter::ServerDemolish_Validate()
{
	// No payload to validate: the RPC carries no target, distance or owner id. Every decision is
	// made server-side in TryDemolishTarget. Returning true here is not trusting the client; it
	// sends nothing that can influence the outcome.
	return true;
}

void ALivingFrontierCharacter::ServerDemolish_Implementation()
{
	// Diagnostics for the demolish probe (KI-027): the same reason the interact path logs its
	// resolved target. Without it a failed probe cannot distinguish "the RPC never arrived" from
	// "it arrived but the server-side re-trace resolved nothing / the wrong actor".
	AActor* Target = TraceInteractTarget();
	UE_LOG(LogLFGameplay, Log, TEXT("LF ServerDemolish: pawn '%s' at %s rot %s resolved target '%s' (%s)"),
		*GetName(),
		*GetActorLocation().ToCompactString(),
		*GetActorRotation().ToCompactString(),
		Target ? *Target->GetName() : TEXT("none"),
		Target ? *Target->GetClass()->GetName() : TEXT("-"));
	TryDemolishTarget(Target);
}

void ALivingFrontierCharacter::RequestSprint(bool bWantsSprint)
{
	// Same entry points the Shift binding calls; on a client those forward the intent to the
	// server via ServerSetSprinting, which is what the remote-client probe is checking.
	if (bWantsSprint)
	{
		BeginSprint();
	}
	else
	{
		EndSprint();
	}
}

void ALivingFrontierCharacter::Say(const FString& Text)
{
	if (HasAuthority())
	{
		// Listen-server host: its own line never crosses the wire, so it goes straight to the relay.
		if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
		{
			Relay->Submit(this, Text);
		}
		return;
	}

	ServerSay(Text);
}

bool ALivingFrontierCharacter::ServerSay_Validate(const FString& Text)
{
	// The payload is checked, unlike the target-less verbs above: an oversized string would be
	// replicated by the call itself, so refusing it here refuses it before any bandwidth is spent.
	return Text.Len() <= ALFChatRelay::MaxWireLength;
}

void ALivingFrontierCharacter::ServerSay_Implementation(const FString& Text)
{
	// The relay re-validates rather than trusting this path: it owns length, emptiness and the rate
	// limit, so a line published here is one the server decided to publish.
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->Submit(this, Text);
	}
}

void ALivingFrontierCharacter::Whisper(const FString& TargetName, const FString& Text)
{
	if (HasAuthority())
	{
		if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
		{
			Relay->SubmitPrivate(this, TargetName, Text);
		}
		return;
	}
	ServerWhisper(TargetName, Text);
}

bool ALivingFrontierCharacter::ServerWhisper_Validate(const FString& TargetName, const FString& Text)
{
	return TargetName.Len() <= ALFChatRelay::MaxTargetNameLength
		&& Text.Len() <= ALFChatRelay::MaxWireLength;
}

void ALivingFrontierCharacter::ServerWhisper_Implementation(const FString& TargetName, const FString& Text)
{
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->SubmitPrivate(this, TargetName, Text);
	}
}

bool ALivingFrontierCharacter::ServerSetSprinting_Validate(bool bWantsSprint)
{
	// A bool carries no exploitable payload; the server decides from its own stamina.
	return true;
}

void ALivingFrontierCharacter::ServerSetSprinting_Implementation(bool bWantsSprint)
{
	if (bWantsSprint)
	{
		// Same reserve rule as BeginSprint: an exhausted player cannot start a sprint by asking.
		if (Stamina > 1.f)
		{
			bSprinting = true;
			GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
		}
		return;
	}

	bSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void ALivingFrontierCharacter::RequestCraftScanner()
{
	if (HasAuthority())
	{
		TryCraftScannerNearby();
		return;
	}
	ServerCraftScanner();
}

bool ALivingFrontierCharacter::ServerCraftScanner_Validate()
{
	// No payload: the server finds the workbench itself, exactly like ServerInteract.
	return true;
}

void ALivingFrontierCharacter::ServerCraftScanner_Implementation()
{
	TryCraftScannerNearby();
}

void ALivingFrontierCharacter::TryCraftScannerNearby()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	// The player clicked a button in the crafting panel rather than aiming at the bench, so find
	// the nearest workbench within reach here. The actual craft is still the production transaction
	// ALFWorkbench::TryCraftScanner (it re-checks the cost and the already-owned flag).
	ALFWorkbench* Best = nullptr;
	float BestDist = InteractRangeCm + 100.f;
	for (TActorIterator<ALFWorkbench> It(GetWorld()); It; ++It)
	{
		const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (Dist <= BestDist)
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	if (Best)
	{
		Best->TryCraftScanner(this);
	}
}

void ALivingFrontierCharacter::RequestCraftMedkit()
{
	if (HasAuthority())
	{
		TryCraftMedkitNearby();
		return;
	}
	ServerCraftMedkit();
}

bool ALivingFrontierCharacter::ServerCraftMedkit_Validate()
{
	// No payload: the server finds the workbench itself, like ServerCraftScanner.
	return true;
}

void ALivingFrontierCharacter::ServerCraftMedkit_Implementation()
{
	TryCraftMedkitNearby();
}

void ALivingFrontierCharacter::TryCraftMedkitNearby()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFWorkbench* Best = nullptr;
	float BestDist = InteractRangeCm + 100.f;
	for (TActorIterator<ALFWorkbench> It(GetWorld()); It; ++It)
	{
		const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (Dist <= BestDist)
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	if (Best)
	{
		// The workbench re-checks the cost and the carried-medkit cap in its own transaction.
		Best->TryCraftMedkit(this);
	}
}

void ALivingFrontierCharacter::RequestUseMedkit()
{
	if (HasAuthority())
	{
		TryUseMedkit();
		return;
	}
	ServerUseMedkit();
}

bool ALivingFrontierCharacter::ServerUseMedkit_Validate()
{
	// No payload: the server decides whether a Medkit is carried and the pawn is hurt.
	return true;
}

void ALivingFrontierCharacter::ServerUseMedkit_Implementation()
{
	TryUseMedkit();
}

bool ALivingFrontierCharacter::TryUseMedkit()
{
	if (!HasAuthority() || Health <= 0)
	{
		return false;
	}
	if (Health >= GetMaxHealth())
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Yellow, TEXT("Health is already full - no Medkit used."));
		}
		return false;
	}
	if (!RemoveResource(FName(TEXT("Medkit")), 1))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				TEXT("No Field Medkit. Craft one at a workbench (2 Ferrite Shard)."));
		}
		return false;
	}

	const int32 Before = Health;
	Health = FMath::Min(GetMaxHealth(), Health + MedkitHealAmount);
	// The health change replicates to clients through Health's ReplicatedUsing property.
	UE_LOG(LogLFGameplay, Log, TEXT("LF %s used a Field Medkit: health %d -> %d (medkits left %d)."),
		*GetName(), Before, Health, GetResourceCount(FName(TEXT("Medkit"))));
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green,
			FString::Printf(TEXT("Field Medkit used: health %d -> %d."), Before, Health));
	}
	return true;
}

bool ALivingFrontierCharacter::TryDemolishTarget(AActor* Target)
{
	if (!HasAuthority() || !Target)
	{
		return false;
	}

	ALFStructure* Structure = Cast<ALFStructure>(Target);
	if (!Structure)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Demolish: refused pawn '%s' - target '%s' is not a structure."),
			*GetName(), *Target->GetName());
		return false;
	}

	// Server-side range re-validation, same slack as the interact path: a modified client can
	// neither pick a building across the basin nor demolish one it is not standing next to.
	// The build gate (TryBuildAtType) measures horizontal (2D) distance, so the demolish gate
	// must as well: a structure seated on raised ground/roof (FindBuildSite traces down from
	// above and can land several metres above the pawn) was buildable but not demolishable from
	// the ground - a fresh character without the Survey Scanner could build a beacon and then
	// be refused demolition at 566 cm 3D / 400 cm 2D (packaged self-check, 2026-12-29).
	const float MaxRange = InteractRangeCm + 150.f;
	if (FVector::Dist2D(Structure->GetActorLocation(), GetActorLocation()) > MaxRange)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Demolish: refused pawn '%s' - structure '%s' is %.0f cm away (max %.0f)."),
			*GetName(), *Structure->GetStructureId(), FVector::Dist2D(Structure->GetActorLocation(), GetActorLocation()), MaxRange);
		return false;
	}

	// Ownership is derived from the same identity the build transaction recorded (KI-026: the
	// stable character id, not the display name), never supplied by the client.
	const FString Name = GetPlayerState() ? GetPlayerState()->GetPlayerName() : GetName();
	const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(Name);
	const FName RefundId = Structure->CostResourceId;
	const int32 RefundAmount = Structure->CostAmount / 2;
	const bool bDemolished = Structure->Demolish(OwnerId);
	if (bDemolished && RefundAmount > 0)
	{
		// Dismantling returns half the build cost so a misplaced structure is not a total loss.
		AddResource(RefundId, RefundAmount);
	}
	else if (!bDemolished)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Demolish: refused pawn '%s' (owner id '%s') - structure '%s' is not owned by it (owner '%s')."),
			*GetName(), *OwnerId, *Structure->GetStructureId(), *Structure->GetOwnerId());
	}
	return bDemolished;
}

void ALivingFrontierCharacter::BuildStructure()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (HasAuthority())
	{
		TryBuildAt(FindBuildSite());
		return;
	}

	// Client: ask the server. The request carries no coordinates, so a modified client cannot
	// choose where its building lands â€” the server re-derives the site from the pawn's transform.
	ServerBuild();
}

bool ALivingFrontierCharacter::ServerBuild_Validate()
{
	// Nothing to validate in the payload: the RPC has no arguments, and the server re-runs the
	// affordability and range checks itself in TryBuildAt. Returning true here is not "trust the
	// client" â€” it is that the client sent no data capable of influencing the outcome.
	return true;
}

void ALivingFrontierCharacter::ServerBuild_Implementation()
{
	const FVector Site = FindBuildSite();
	UE_LOG(LogLFGameplay, Log, TEXT("LF ServerBuild: pawn '%s' at %s requested build at %s"),
		*GetName(),
		*GetActorLocation().ToCompactString(),
		*Site.ToCompactString());
	TryBuildAt(Site);
}

void ALivingFrontierCharacter::BuildBeacon()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	if (HasAuthority())
	{
		TryBuildAtType(FindBuildSite(), ELFStructureType::Beacon);
		return;
	}

	// Client: ask the server. Like ServerBuild, the payload carries no type and no location, so a
	// modified client can neither place a beacon for the habitat price nor choose where it lands.
	ServerBuildBeacon();
}

bool ALivingFrontierCharacter::ServerBuildBeacon_Validate()
{
	// No payload to validate: the server re-derives the site and re-runs the cost gate itself.
	return true;
}

void ALivingFrontierCharacter::ServerBuildBeacon_Implementation()
{
	const FVector Site = FindBuildSite();
	UE_LOG(LogLFGameplay, Log, TEXT("LF ServerBuildBeacon: pawn '%s' at %s requested beacon at %s"),
		*GetName(),
		*GetActorLocation().ToCompactString(),
		*Site.ToCompactString());
	TryBuildAtType(Site, ELFStructureType::Beacon);
}

FVector ALivingFrontierCharacter::FindBuildSite() const
{
	// Placement is derived from the pawn, never from a client-supplied point. Forward is the
	// pawn's facing rather than the camera's aim: the server does not drive a remote pawn's
	// camera boom, so using it here would let the resolved site differ from the one the player
	// saw (the same reasoning as TraceInteractTarget, KI-017).
	FVector Forward = GetActorForwardVector();
	Forward.Z = 0.f;
	if (!Forward.Normalize())
	{
		Forward = FVector::ForwardVector;
	}

	FVector Site = GetActorLocation() + Forward * BuildRangeCm;

	// Seat the structure on the ground rather than at the pawn's mid-height, so a slope does not
	// leave it floating or buried.
	if (GetWorld())
	{
		FHitResult Hit;
		const FCollisionQueryParams Params(FName(TEXT("BuildSiteTrace")), false, this);
		const FVector Start = Site + FVector(0.f, 0.f, 300.f);
		const FVector End = Site - FVector(0.f, 0.f, 1000.f);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			Site = Hit.ImpactPoint;
		}
	}
	return Site;
}

AActor* ALivingFrontierCharacter::TryBuildAt(const FVector& Site)
{
	// The default build verb places a habitat. Kept as its own entry point because every existing
	// caller (the ServerBuild RPC and the authority self-check) means "the normal structure".
	return TryBuildAtType(Site, ELFStructureType::Habitat);
}

AActor* ALivingFrontierCharacter::TryBuildAtType(const FVector& Site, ELFStructureType Type)
{
	if (!HasAuthority() || !GetWorld())
	{
		return nullptr;
	}

	// Range re-validation from the pawn's own position. The RPC carries no location, but the
	// self-check and any future caller can pass one, so the gate lives here rather than in the
	// caller. Slack matches the interact path's margin for interpolation and latency.
	if (FVector::Dist2D(Site, GetActorLocation()) > BuildRangeCm + 150.f)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Build: refused pawn '%s' - site %s is out of range of %s (2D %.0f cm)."),
			*GetName(), *Site.ToCompactString(), *GetActorLocation().ToCompactString(),
			FVector::Dist2D(Site, GetActorLocation()));
		return nullptr;
	}

	// Cost gate: refuse before spawning, so a failed build leaves no orphan actor behind.
	//
	// The price is per type, so it must NOT be read from the class defaults: the beacon is
	// cheaper than the habitat, and gating on the default would refuse a player who can afford
	// the beacon they asked for. The structure itself re-checks the same number when it charges.
	const ALFStructure* Defaults = GetDefault<ALFStructure>();
	const FName CostId = Defaults ? Defaults->CostResourceId : FName(TEXT("FerriteShard"));
	const int32 CostForBuild = ALFStructure::GetCostForType(Type);
	if (GetResourceCount(CostId) < CostForBuild)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Build: refused pawn '%s' - insufficient %s (have %d, need %d)."),
			*GetName(), *CostId.ToString(), GetResourceCount(CostId), CostForBuild);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red,
				FString::Printf(TEXT("Need %s to build (have %d)."),
					*FString::Printf(TEXT("%d x %s"), CostForBuild, *CostId.ToString()),
					GetResourceCount(CostId)));
		}
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALFStructure* Built = GetWorld()->SpawnActor<ALFStructure>(
		ALFStructure::StaticClass(), Site, FRotator(0.f, GetActorRotation().Yaw, 0.f), Params);
	if (!Built)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Build: refused pawn '%s' - could not spawn at %s."),
			*GetName(), *Site.ToCompactString());
		return nullptr;
	}

	// Type before charge: TryCompleteConstruction reads CostAmount, which ConfigureAsBeacon sets.
	if (Type == ELFStructureType::Beacon)
	{
		Built->ConfigureAsBeacon();
	}

	// Charging happens inside the structure so ownership and cost stay one transaction; if it
	// refuses, the actor is already spawned, so remove it rather than leaving a free building.
	if (!Built->TryCompleteConstruction(this))
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Build: refused pawn '%s' - construction transaction declined at %s (settlement permission or cost)."),
			*GetName(), *Site.ToCompactString());
		Built->Destroy();
		return nullptr;
	}

	++StructuresBuilt;
	return Built;
}

FLFInventoryEntry* ALivingFrontierCharacter::FindInventoryEntry(FName ResourceId)
{
	return Inventory.FindByPredicate([ResourceId](const FLFInventoryEntry& Entry)
	{
		return Entry.ResourceId == ResourceId;
	});
}

const FLFInventoryEntry* ALivingFrontierCharacter::FindInventoryEntry(FName ResourceId) const
{
	return Inventory.FindByPredicate([ResourceId](const FLFInventoryEntry& Entry)
	{
		return Entry.ResourceId == ResourceId;
	});
}

void ALivingFrontierCharacter::AddResource(FName ResourceId, int32 Count)
{
	if (!HasAuthority() || Count == 0)
	{
		return;
	}

	if (FLFInventoryEntry* Entry = FindInventoryEntry(ResourceId))
	{
		Entry->Count = FMath::Max(0, Entry->Count + Count);
	}
	else
	{
		FLFInventoryEntry NewEntry;
		NewEntry.ResourceId = ResourceId;
		NewEntry.Count = FMath::Max(0, Count);
		Inventory.Add(NewEntry);
	}
	OnRep_Inventory();

	// A change to authoritative state is what triggers a debounced write.
	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
}

int32 ALivingFrontierCharacter::GetResourceCount(FName ResourceId) const
{
	const FLFInventoryEntry* Entry = FindInventoryEntry(ResourceId);
	return Entry ? Entry->Count : 0;
}

bool ALivingFrontierCharacter::RemoveResource(FName ResourceId, int32 Count)
{
	if (!HasAuthority() || Count <= 0)
	{
		return false;
	}

	FLFInventoryEntry* Entry = FindInventoryEntry(ResourceId);
	if (!Entry || Entry->Count < Count)
	{
		return false;
	}
	Entry->Count -= Count;
	OnRep_Inventory();
	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
	return true;
}

void ALivingFrontierCharacter::GrantScanner()
{
	if (!HasAuthority() || bHasScanner)
	{
		return;
	}
	bHasScanner = true;
	ApplyScannerState(true);
	OnRep_HasScanner();
	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
}

TArray<FLFNakamaItemStack> ALivingFrontierCharacter::ExportInventoryForPersistence() const
{
	TArray<FLFNakamaItemStack> Stacks;
	Stacks.Reserve(Inventory.Num());
	for (const FLFInventoryEntry& Entry : Inventory)
	{
		// Only non-empty stacks go over the wire: the backend rejects duplicate ids, and a
		// zero-count stack carries no information a fresh join could not infer.
		if (Entry.Count <= 0)
		{
			continue;
		}
		FLFNakamaItemStack Stack;
		Stack.Id = Entry.ResourceId.ToString();
		Stack.Count = Entry.Count;
		Stacks.Add(Stack);
	}
	return Stacks;
}

void ALivingFrontierCharacter::RestorePersistedState(bool bInHasScanner, const TArray<FLFNakamaItemStack>& Stacks, const FVector& Position)
{
	if (!HasAuthority())
	{
		return;
	}

	Inventory.Reset();
	for (const FLFNakamaItemStack& Stack : Stacks)
	{
		if (Stack.Id.IsEmpty() || Stack.Count <= 0)
		{
			continue;
		}
		FLFInventoryEntry Entry;
		Entry.ResourceId = FName(*Stack.Id);
		Entry.Count = Stack.Count;
		Inventory.Add(Entry);
	}

	bHasScanner = bInHasScanner;
	ApplyScannerState(bHasScanner);

	// Replicate the restored values to every client watching this pawn.
	OnRep_Inventory();
	OnRep_HasScanner();
}

void ALivingFrontierCharacter::RestoreCredits(int32 InCredits)
{
	if (!HasAuthority())
	{
		return;
	}
	Credits = FMath::Clamp(InCredits, 0, MaxCredits);
	OnRep_Credits();
}

void ALivingFrontierCharacter::ApplyScannerState(bool bNewHasScanner)
{
	InteractRangeCm = bNewHasScanner ? ScannerInteractRangeCm : BaseInteractRangeCm;
}

void ALivingFrontierCharacter::OnRep_Inventory()
{
	// Replicated map changed (initial replication or a server mutation). The HUD polls
	// GetResourceCount() while drawing, so nothing to cache here; presentation feedback
	// (pickup VFX/SFX) hooks in at this point without ever touching authority code.
}

void ALivingFrontierCharacter::OnRep_HasScanner()
{
	ApplyScannerState(bHasScanner);
	if (bHasScanner && IsLocallyControlled() && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.f, FColor::Cyan, TEXT("Survey Scanner online: interact range extended."));
	}
}

void ALivingFrontierCharacter::AddCredits(int32 Amount)
{
	// Server-authoritative, like every other mutation on this pawn. A client calling this
	// mutates nothing, which is the same guard inventory uses.
	if (!HasAuthority() || Amount <= 0)
	{
		return;
	}

	// Clamp rather than wrap: the backend rejects out-of-range balances, so letting the value
	// exceed the ceiling here would make the next save fail for a reason that looks unrelated.
	Credits = FMath::Clamp<int64>(static_cast<int64>(Credits) + Amount, 0, MaxCredits);
	OnRep_Credits();

	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
}

bool ALivingFrontierCharacter::SpendCredits(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0 || Credits < Amount)
	{
		return false;
	}

	Credits -= Amount;
	OnRep_Credits();

	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
	return true;
}

void ALivingFrontierCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Footsteps (T-151): a soft step on a timer while THIS client's own pawn walks on the ground.
	// Presentation only - never replicated, never gameplay state - and scaled by the local SFX
	// volume so Sound: Off silences it. One step per ~180 cm of travel, clamped to a human
	// cadence so walking is slower and sprinting faster. Runs on clients as well as the listen
	// host, so it sits before the server-only early return below.
	if (IsLocallyControlled() && Health > 0)
	{
		const float Speed = GetVelocity().Size2D();
		const bool bOnGround = GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround();
		if (bOnGround && Speed > 40.f)
		{
			FootstepTimer -= DeltaSeconds;
			if (FootstepTimer <= 0.f)
			{
				const float StepVolume = FLFClientSettings::GetSfxVolume();
				if (FootstepSound && StepVolume > 0.f)
				{
					UGameplayStatics::PlaySound2D(this, FootstepSound, StepVolume * 0.7f);
				}
				FootstepTimer = FMath::Clamp(180.f / FMath::Max(Speed, 1.f), 0.26f, 0.7f);
			}
		}
		else
		{
			FootstepTimer = 0.f;
		}

		if (FollowCamera && CameraBoom)
		{
			const bool bSprintCamera = bSprinting && Speed > 50.f;
			const bool bCrouchCamera = GetCharacterMovement() && GetCharacterMovement()->IsCrouching();
			const float DesiredFov = bSprintCamera ? 84.f : (bCrouchCamera ? 74.f : 78.f);
			const float DesiredArm = bSprintCamera ? 445.f : (bCrouchCamera ? 355.f : 410.f);
			FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, DesiredFov, DeltaSeconds, 6.f));
			CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, DesiredArm, DeltaSeconds, 6.f);
		}
	}

	if (ExplorerBodyMesh && Health > 0 && GetNetMode() != NM_DedicatedServer && DeltaSeconds > 0.f)
	{
		const float Speed = GetVelocity().Size2D();
		const bool bOnGround = GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround();
		const bool bCrouch = GetCharacterMovement() && GetCharacterMovement()->IsCrouching();
		const float MoveAlpha = bOnGround ? FMath::Clamp(Speed / SprintSpeed, 0.f, 1.f) : 0.f;
		const float CurrentYaw = GetActorRotation().Yaw;
		const float YawRate = FMath::FindDeltaAngleDegrees(LastBodyYaw, CurrentYaw) / FMath::Max(DeltaSeconds, 0.001f);
		LastBodyYaw = CurrentYaw;
		SmoothedBank = FMath::FInterpTo(SmoothedBank, FMath::Clamp(YawRate * 0.035f, -10.f, 10.f) * MoveAlpha, DeltaSeconds, 8.f);

		if (MoveAlpha > 0.05f)
		{
			LocomotionPhase += DeltaSeconds * FMath::Lerp(6.5f, 11.5f, MoveAlpha);
		}
		const float Breath = FMath::Sin(GetWorld()->GetTimeSeconds() * 2.0f);
		const float StrideBob = MoveAlpha > 0.05f ? FMath::Abs(FMath::Sin(LocomotionPhase)) * (3.5f + 4.5f * MoveAlpha) : Breath * 0.6f;
		const float StrideRoll = MoveAlpha > 0.05f ? FMath::Sin(LocomotionPhase) * (2.0f + 2.5f * MoveAlpha) : 0.f;
		const float ForwardLean = -(MoveAlpha * (bSprinting ? 8.5f : 4.0f) + (bCrouch ? 5.0f : 0.f));
		const float TargetZ = BodyBaseZ + (bCrouch ? 12.f : 0.f) + StrideBob;
		const FVector CurLoc = ExplorerBodyMesh->GetRelativeLocation();
		ExplorerBodyMesh->SetRelativeLocation(FVector(0.f, 0.f, FMath::FInterpTo(CurLoc.Z, TargetZ, DeltaSeconds, 14.f)));
		const FRotator TargetRot(ForwardLean, 0.f, StrideRoll + SmoothedBank);
		ExplorerBodyMesh->SetRelativeRotation(FMath::RInterpTo(ExplorerBodyMesh->GetRelativeRotation(), TargetRot, DeltaSeconds, 12.f));
		const float TargetScaleZ = BodyBaseScale.Z * (bCrouch ? 0.80f : (1.0f + Breath * 0.008f * (1.f - MoveAlpha)));
		const FVector CurScale = ExplorerBodyMesh->GetRelativeScale3D();
		ExplorerBodyMesh->SetRelativeScale3D(FVector(BodyBaseScale.X, BodyBaseScale.Y, FMath::FInterpTo(CurScale.Z, TargetScaleZ, DeltaSeconds, 10.f)));
	}

	// Out-of-world recovery is a server decision (KI-024). A client must never be able to
	// teleport itself by reporting a bad position, and the server already owns the pawn's
	// authoritative transform, so the check belongs here and runs on a coarse interval.
	if (!HasAuthority())
	{
		return;
	}

	// Stamina: spent only while the pawn is actually sprinting and moving, regenerated otherwise.
	// Server-authoritative like health, so a modified client cannot give itself infinite sprint.
	{
		const bool bActuallySprinting = bSprinting && GetVelocity().Size2D() > 50.f;
		if (bActuallySprinting)
		{
			Stamina = FMath::Max(0.f, Stamina - StaminaDrainPerSecond * DeltaSeconds);
			if (Stamina <= 0.f)
			{
				EndSprint();
			}
		}
		else
		{
			Stamina = FMath::Min(MaxStamina, Stamina + StaminaRegenPerSecond * DeltaSeconds);
		}
	}

	// Out-of-combat health regeneration: after 8 seconds without damage, recover 4 health/s.
	// Server-authoritative; stops at the level-scaled maximum and never revives a dead pawn.
	TimeSinceDamage += DeltaSeconds;
	if (Health > 0 && Health < GetMaxHealth() && TimeSinceDamage >= HealthRegenDelaySeconds)
	{
		HealthRegenAccumulator += HealthRegenPerSecond * DeltaSeconds;
		const int32 Whole = FMath::FloorToInt(HealthRegenAccumulator);
		if (Whole > 0)
		{
			HealthRegenAccumulator -= static_cast<float>(Whole);
			Health = FMath::Min(GetMaxHealth(), Health + Whole);
		}
	}
	else if (TimeSinceDamage < HealthRegenDelaySeconds)
	{
		HealthRegenAccumulator = 0.f;
	}

	OutOfWorldCheckAccumulator += DeltaSeconds;
	if (OutOfWorldCheckAccumulator < OutOfWorldCheckInterval)
	{
		return;
	}
	OutOfWorldCheckAccumulator = 0.f;

	if (IsOutOfWorld())
	{
		RecoverFromOutOfWorld();
	}
}

bool ALivingFrontierCharacter::IsPositionInPlayableWorld(const FVector& Position)
{
	// NaN/inf compares false everywhere, so guard finiteness explicitly rather than relying on
	// the range test (a non-finite stored position would otherwise slip through one branch).
	if (!FMath::IsFinite(Position.X) || !FMath::IsFinite(Position.Y) || !FMath::IsFinite(Position.Z))
	{
		return false;
	}
	return Position.Z >= KillZ && Position.Z <= MaxWorldZ;
}

bool ALivingFrontierCharacter::IsOutOfWorld() const
{
	return !IsPositionInPlayableWorld(GetActorLocation());
}

void ALivingFrontierCharacter::RecoverFromOutOfWorld()
{
	const FVector Bad = GetActorLocation();

	// Recover to the basin's spawn area rather than to the pawn's last position: the last
	// position is by definition outside playable space. This also avoids "recovering" a pawn
	// that is still falling, which would simply drop it again.
	const FVector SafeSpawn(0.f, 0.f, 150.f);

	SetActorLocation(SafeSpawn, false, nullptr, ETeleportType::TeleportPhysics);

	// A falling pawn carries ~5000 cm/s downward; clearing it stops the recovery from being
	// immediately undone by that momentum on the next frame.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}

	UE_LOG(LogLFGameplay, Warning,
		TEXT("LF recovered pawn '%s' from out-of-world position %s -> %s"),
		*GetName(), *Bad.ToCompactString(), *SafeSpawn.ToCompactString());
}

void ALivingFrontierCharacter::OnRep_Credits()
{
	// The HUD polls GetCredits() while drawing, so there is nothing to cache here. Presentation
	// feedback (balance tick, pickup flourish) would hook in at this point.
}

void ALivingFrontierCharacter::OnRep_Health()
{
	// The HUD polls GetHealth() while drawing; nothing to cache here.
}

float ALivingFrontierCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	// Server-authoritative: a client cannot damage anyone by calling this - the value is
	// recomputed and replicated from the server's own copy.
	if (!HasAuthority() || DamageAmount <= 0.f || Health <= 0 || !CanBeDamaged())
	{
		return 0.f;
	}

	const int32 Applied = FMath::Max(1, FMath::RoundToInt(DamageAmount));
	Health = FMath::Max(0, Health - Applied);
	TimeSinceDamage = 0.f;

	UE_LOG(LogLFGameplay, Log, TEXT("LF %s took %d damage from %s (health %d)"),
		*GetName(), Applied, DamageCauser ? *DamageCauser->GetName() : TEXT("unknown"), Health);

	if (Health <= 0)
	{
		DieAndRespawn();
	}
	return static_cast<float>(Applied);
}

void ALivingFrontierCharacter::DieAndRespawn()
{
	const FVector DeathLocation = GetActorLocation();

	// A death is currently non-punitive: the character respawns with full health, keeping the
	// inventory that persistence has already saved. There is no drop or corpse system yet, so
	// losing items here would only be an unverified penalty.
	//
	// Aether Beacon respawn anchor: the nearest standing beacon this character owns replaces the
	// basin spawn. That is the beacon's gameplay payoff - a structure that is merely a cheaper hut
	// is not worth the ferrite. The beacon's centre is its actor location and its 800 cm mast
	// reaches 400 cm down to the ground, so the pawn is stood 180 cm to the side of the mast (not
	// inside it) at a ground-traced height, with the basin spawn as the fallback when no owned
	// beacon stands.
	FVector RespawnLocation(0.f, 0.f, 150.f);
	bool bRespawnedAtBeacon = false;
	const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(
		GetPlayerState() ? GetPlayerState()->GetPlayerName() : GetName());

	ALFStructure* Anchor = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ALFStructure> It(GetWorld()); It; ++It)
	{
		ALFStructure* Candidate = *It;
		if (!Candidate || !Candidate->IsConstructionComplete() || Candidate->GetStructureType() != ELFStructureType::Beacon)
		{
			continue;
		}
		if (Candidate->GetOwnerId() != OwnerId)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(Candidate->GetActorLocation(), DeathLocation);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Anchor = Candidate;
		}
	}

	if (Anchor)
	{
		const FVector Base = Anchor->GetActorLocation() - FVector(0.f, 0.f, 400.f);
		const FVector Side = Anchor->GetActorRightVector() * 180.f;
		FVector Stand = Base + Side;
		if (GetWorld())
		{
			// Seat the pawn on the terrain beside the beacon: the base is the mast's ground point,
			// but a hillside can sit above or below it. The beacon itself is 150 cm wide, so the
			// 180 cm side offset is clear of its collider and the trace looks at open ground.
			FHitResult Hit;
			const FCollisionQueryParams Params(FName(TEXT("BeaconRespawnTrace")), false, this);
			const FVector Start = Stand + FVector(0.f, 0.f, 300.f);
			const FVector End = Stand - FVector(0.f, 0.f, 700.f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
			{
				Stand.Z = Hit.ImpactPoint.Z;
			}
			else
			{
				Stand.Z = Base.Z;
			}
		}
		const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.f;
		RespawnLocation = Stand + FVector(0.f, 0.f, HalfHeight + 2.f);
		bRespawnedAtBeacon = true;
	}

	const FVector BasinSpawn(0.f, 0.f, 150.f);
	Health = GetMaxHealth();
	// Death/respawn feedback (T-179): the replicated counter rises once per death; the HUD shows a
	// "respawned at ..." toast when it changes. LastRespawnKind tells the HUD where it stood.
	LastRespawnKind = bRespawnedAtBeacon ? 1 : 0;
	++RespawnCount;
	SetActorLocation(RespawnLocation, false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
	}

	if (bRespawnedAtBeacon)
	{
		UE_LOG(LogLFGameplay, Log, TEXT("LF %s died at %s and respawned at its Aether Beacon '%s' at %s (health %d)."),
			*GetName(), *DeathLocation.ToCompactString(), *Anchor->GetStructureId(),
			*RespawnLocation.ToCompactString(), Health);
	}
	else
	{
		UE_LOG(LogLFGameplay, Log, TEXT("LF %s died at %s and respawned at the basin spawn (health %d)."),
			*GetName(), *DeathLocation.ToCompactString(), Health);
	}
}

int32 ALivingFrontierCharacter::TotalXpForLevel(int32 InLevel)
{
	if (InLevel <= 1)
	{
		return 0;
	}
	// Quadratic curve: level N costs 100 * (N-1)^2. Level 2 = 100, level 5 = 1600, level 20 =
	// 36100. Deliberately gentle at the start so the first level-up arrives during the opening
	// harvest run rather than hours in, which is what makes progression legible to a new player.
	const int64 N = static_cast<int64>(InLevel) - 1;
	return static_cast<int32>(FMath::Min<int64>(100 * N * N, MaxXp));
}

int32 ALivingFrontierCharacter::GetXpToNextLevel() const
{
	if (Level >= MaxLevel)
	{
		return 0;
	}
	return FMath::Max(0, TotalXpForLevel(Level + 1) - Xp);
}

int32 ALivingFrontierCharacter::AwardXp(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0 || Level >= MaxLevel)
	{
		return 0;
	}

	// Clamp rather than wrap: the backend rejects xp outside 0..MaxXp, so overflow here would
	// turn into a failed save that looks unrelated to its cause.
	Xp = FMath::Clamp<int64>(static_cast<int64>(Xp) + Amount, 0, MaxXp);

	int32 LevelsGained = 0;
	while (Level < MaxLevel && Xp >= TotalXpForLevel(Level + 1))
	{
		++Level;
		++LevelsGained;
	}

	if (LevelsGained > 0)
	{
		// Level-up also heals: one HealthPerLevel point per level gained, capped at the new maximum.
		Health = FMath::Min(GetMaxHealth(), Health + LevelsGained * HealthPerLevel);
	}

	OnRep_Progression();

	if (LevelsGained > 0 && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green,
			FString::Printf(TEXT("Level %d reached. Max health %d. Health %d."), Level, GetMaxHealth(), Health));
	}
	if (PersistenceComponent)
	{
		PersistenceComponent->MarkDirty();
	}
	return LevelsGained;
}

void ALivingFrontierCharacter::RestoreProgression(int32 InLevel, int32 InXp)
{
	if (!HasAuthority())
	{
		return;
	}
	Level = FMath::Clamp(InLevel, 1, MaxLevel);
	Xp = FMath::Clamp(InXp, 0, MaxXp);
	OnRep_Progression();
}

void ALivingFrontierCharacter::OnRep_Progression()
{
	// Polled by the HUD each frame; kept as a hook for level-up presentation on clients.
}
