#include "LFDiscoverySite.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerState.h"
#include "LFChatRelay.h"
#include "LivingFrontierCharacter.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ALFDiscoverySite::ALFDiscoverySite()
{
	// Ticks for the marker's presentation only (beacon breathing and the charting pulse). No
	// gameplay state is advanced here, so this is safe on server and clients alike.
	PrimaryActorTick.bCanEverTick = true;

	// Discovery state is decided on the server and must be visible to every client.
	// Direct flag assignment rather than SetReplicates(): the setter runs on the CDO before the
	// actor is initialised and emits LogActor warnings at cook (KI-010).
	bReplicates = true;
	SetReplicateMovement(false);

	MarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MarkerMesh"));
	RootComponent = MarkerMesh;

	// Authored crystal formation used as a survey marker. Falls back to an engine shape so a
	// missing asset degrades to something visible rather than an invisible interactable.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Marker(TEXT("/Game/Art/Meshes/SM_FerriteCluster"));
	if (Marker.Succeeded())
	{
		MarkerMesh->SetStaticMesh(Marker.Object);
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Fallback(TEXT("/Engine/BasicShapes/Cylinder"));
		if (Fallback.Succeeded())
		{
			MarkerMesh->SetStaticMesh(Fallback.Object);
		}
	}

	// Two states so a surveyed site reads differently at a glance: idle (amber) and discovered
	// (cyan). The materials are the same authored crystal family the basin already ships.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Idle(TEXT("/Game/Materials/M_Crystal"));
	if (Idle.Succeeded())
	{
		IdleMaterial = Idle.Object;
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Found(TEXT("/Game/Materials/M_Grazer"));
	if (Found.Succeeded())
	{
		DiscoveredMaterial = Found.Object;
	}
	if (IdleMaterial)
	{
		MarkerMesh->SetMaterial(0, IdleMaterial);
	}

	// Visibility-blocking collision is required: TraceInteractTarget uses ECC_Visibility, so
	// without it the scanner's trace would pass straight through the marker and never resolve
	// the site (the same defect class as KI-017 / the rock-occlusion bug in KI-008).
	MarkerMesh->SetCollisionObjectType(ECC_WorldDynamic);
	MarkerMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	MarkerMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	MarkerMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	MarkerMesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 2.2f));

	Beacon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(RootComponent);
	Beacon->SetRelativeLocation(FVector(0.f, 0.f, 180.f));
	Beacon->SetIntensity(3000.f);
	Beacon->SetAttenuationRadius(1400.f);
	Beacon->SetLightColor(FLinearColor(1.f, 0.55f, 0.15f)); // amber: unscanned
	Beacon->SetCastShadows(false); // a marker light must not pay for shadow casting
}

void ALFDiscoverySite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFDiscoverySite, bDiscovered);
}

void ALFDiscoverySite::BeginPlay()
{
	Super::BeginPlay();
	ApplyDiscoveredState();
}

void ALFDiscoverySite::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Beacon || !MarkerMesh)
	{
		return;
	}

	IdleTime += DeltaSeconds;

	// Slow breathing so an idle marker reads as an active instrument rather than a static prop.
	const float Breath = 0.85f + 0.15f * FMath::Sin(IdleTime * 1.6f);
	float Intensity = (bDiscovered ? 1400.f : 3000.f) * Breath;
	float ScaleBoost = 1.f;

	if (PulseRemaining > 0.f)
	{
		PulseRemaining = FMath::Max(0.f, PulseRemaining - DeltaSeconds);
		const float Alpha = PulseRemaining / PulseDuration; // 1 -> 0
		// Bright flash and a brief swell of the marker: the visible "ping" of a charted site.
		Intensity += 7000.f * Alpha;
		ScaleBoost += 0.30f * Alpha;
	}

	Beacon->SetIntensity(Intensity);
	MarkerMesh->SetRelativeScale3D(FVector(1.2f, 1.2f, 2.2f) * ScaleBoost);
}

bool ALFDiscoverySite::Discover(ALivingFrontierCharacter* Discoverer)
{
	// Server-authoritative: a client calling this has no authority over site state or over the
	// collector's journal, so it is a no-op there.
	if (!HasAuthority() || !Discoverer)
	{
		return false;
	}

	// Per-character journal first. The world's bDiscovered flag only drives the shared "charted"
	// visual; it must not bar another character from charting the same site in their own journal.
	// Every character is paid once because RecordDiscovery refuses a repeat for that character.
	if (!Discoverer->RecordDiscovery(SiteId))
	{
		return false;
	}

	// The first character to chart the site flips the world-known presentation; later characters
	// still get their journal entry and reward but do not re-run the presentation pulse.
	if (!bDiscovered)
	{
		bDiscovered = true;
		ApplyDiscoveredState();
		PulseRemaining = PulseDuration;
	}

	Discoverer->AddCredits(CreditReward);
	Discoverer->AwardXp(XpReward);

	// Full-survey bonus: once this character's journal reaches the number of sites in the world,
	// pay the completion reward. RecordDiscovery refused a repeat for this character, so this can
	// only fire on the transition to a full journal (if the world later gains sites, charting the
	// new last one completes the survey again).
	int32 TotalSites = 0;
	if (UWorld* World = Discoverer->GetWorld())
	{
		for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
		{
			++TotalSites;
		}
	}
	if (TotalSites > 0 && Discoverer->GetDiscoveryCount() >= TotalSites)
	{
		Discoverer->AddCredits(SurveyCompletionCreditReward);
		Discoverer->AwardXp(SurveyCompletionXpReward);
		UE_LOG(LogTemp, Log, TEXT("LF discovery: %s completed the survey (%d/%d sites) - bonus xp %d, credits %d"),
			*Discoverer->GetName(), Discoverer->GetDiscoveryCount(), TotalSites,
			SurveyCompletionXpReward, SurveyCompletionCreditReward);
		if (ALFChatRelay* Relay = ALFChatRelay::Get(Discoverer->GetWorld()))
		{
			const FString Charter = Discoverer->GetPlayerState() ? Discoverer->GetPlayerState()->GetPlayerName() : Discoverer->GetName();
			Relay->AnnounceSystem(FString::Printf(TEXT("%s charted every discovery site in the Basin."), *Charter));
		}
	}

	UE_LOG(LogTemp, Log, TEXT("LF discovery: %s surveyed '%s' by %s (xp %d, credits %d)"),
		*SiteId.ToString(), *DisplayName.ToString(), *Discoverer->GetName(), XpReward, CreditReward);
	return true;
}

void ALFDiscoverySite::OnRep_Discovered()
{
	ApplyDiscoveredState();
	if (bDiscovered)
	{
		// The client's first sight of the charted state is the moment to pulse - the server's
		// own pulse happened when it flipped the flag.
		PulseRemaining = PulseDuration;
	}
}

void ALFDiscoverySite::ApplyDiscoveredState()
{
	if (bDiscovered)
	{
		if (DiscoveredMaterial)
		{
			MarkerMesh->SetMaterial(0, DiscoveredMaterial);
		}
		Beacon->SetLightColor(FLinearColor(0.25f, 0.9f, 1.f)); // cyan: charted
		Beacon->SetIntensity(1400.f);
	}
	else
	{
		if (IdleMaterial)
		{
			MarkerMesh->SetMaterial(0, IdleMaterial);
		}
		Beacon->SetLightColor(FLinearColor(1.f, 0.55f, 0.15f));
		Beacon->SetIntensity(3000.f);
	}
}
