#include "LivingFrontierGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/PlayerStart.h"
#include "LFAutoTestReporter.h"
#include "LFChatRelay.h"
#include "LFGameplay.h"
#include "LFLandingHUD.h"
#include "LFPlayerController.h"
#include "LFTradeSession.h"
#include "LFVisualCapture.h"
#include "LFWorldEventDirector.h"
#include "LivingFrontierCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

ALivingFrontierGameMode::ALivingFrontierGameMode()
{
	DefaultPawnClass = ALivingFrontierCharacter::StaticClass();
	HUDClass = ALFLandingHUD::StaticClass();
	PlayerControllerClass = ALFPlayerController::StaticClass();
}

// True when the character capsule fits at Location/Rotation. Shared by the start fallback.
static bool LFSpawnPointIsFree(UWorld* World, const APawn* PawnToFit, const FVector& Location, const FRotator& Rotation)
{
	return World && PawnToFit && !World->EncroachingBlockingGeometry(PawnToFit, Location, Rotation);
}

AActor* ALivingFrontierGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	AActor* Start = Super::ChoosePlayerStart_Implementation(Player);
	UWorld* World = GetWorld();
	UClass* PawnClass = Player ? GetDefaultPawnClassForController(Player) : nullptr;
	APawn* PawnToFit = PawnClass ? PawnClass->GetDefaultObject<APawn>() : nullptr;
	if (!PawnToFit && PawnClass)
	{
		PawnToFit = Cast<APawn>(PawnClass->GetDefaultObject());
	}

	if (!Start && World && PawnToFit)
	{
		// KI-024 follow-up: after the 100x collision hull was fixed, the next blocker showed up -
		// a structure standing on the PlayerStart at (0,0,250). The developer self-check builds
		// one there on every harness run and the world document persists it, and a player can
		// build there too. When every APlayerStart is encroached and the engine's FindTeleportSpot
		// cannot escape, Super returns nullptr and the engine refuses to spawn a pawn at all
		// ("Couldn't spawn Pawn"): no client can join. Fallback: walk outward from the map's
		// PlayerStart in rings and move the start actor to the first free spot. Runtime-only;
		// the map asset is untouched.
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			APlayerStart* SpawnPoint = *It;
			if (!SpawnPoint)
			{
				continue;
			}
			const FVector Base = SpawnPoint->GetActorLocation();
			const FRotator Rotation = SpawnPoint->GetActorRotation();
			for (int32 Ring = 0; Ring <= 40 && !Start; ++Ring)
			{
				const float Radius = Ring * 100.f;
				const int32 Steps = Ring == 0 ? 1 : 16;
				for (int32 Step = 0; Step < Steps; ++Step)
				{
					const float Angle = (2.f * PI * Step) / Steps;
					const FVector Candidate = Base + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
					if (!LFSpawnPointIsFree(World, PawnToFit, Candidate, Rotation))
					{
						continue;
					}
					// The map's PlayerStart is static mobility, so SetActorLocation on it is a no-op
					// (observed: the log after the move still read Z=250 and the client got no pawn).
					// Return a transient TargetPoint at the free spot instead; the engine accepts any
					// actor from ChoosePlayerStart and uses its transform as the spawn transform.
					FActorSpawnParameters SpawnParams;
					SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					ATargetPoint* SafeSpot = World->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(), Candidate, Rotation, SpawnParams);
					Start = SafeSpot;
					UE_LOG(LogLFGameplay, Warning,
						TEXT("LF spawn: PlayerStart at %s was occupied; using a free spawn point at %s for '%s'."),
						*Base.ToCompactString(), *Candidate.ToCompactString(), *GetNameSafe(Player));
					break;
				}
			}
			if (Start)
			{
				break;
			}
		}
	}

	if (Start && Start->GetActorLocation().Z > 20000.f)
	{
		// KI-024 defensive guard. The map's PlayerStart was later measured at (0, 0, 250) yaw 35
		// (Tools/probe_playerstart.py), so it is NOT the source of the high spawns. This clamp only
		// protects against a future map edit putting a start above the playable volume. The high
		// spawn came from 100x-too-large collision hulls around the blockout scenery, which made
		// the engine push spawning clients to Z~96,900 (see Art/Source/fix_collision.py).
		const float WasZ = Start->GetActorLocation().Z;
		Start->SetActorLocation(FVector(0.f, 0.f, 150.f));
		UE_LOG(LogTemp, Warning, TEXT("LF spawn: PlayerStart was above the playable world (Z=%.0f); clamped to basin spawn."), WasZ);
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LF spawn: '%s' -> '%s' at %s"), *GetNameSafe(Player), *GetNameSafe(Start),
		Start ? *Start->GetActorLocation().ToCompactString() : TEXT("<null>"));
	return Start;
}

void ALivingFrontierGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Multiplayer verification harness: only the server spawns the replicated counters,
	// and only when the run explicitly asks for it (NETWORKING.md §13).
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	// The trade broker exists in every server session, not only test runs: it is the glue
	// between the in-game trade panel and the backend escrow RPCs. Clients only look it up.
	{
		FActorSpawnParameters TradeParams;
		TradeParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<ALFTradeSession>(ALFTradeSession::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, TradeParams);
	}

	// Same rule for chat: one relay per server session, spawned unconditionally so a player can
	// talk in any session rather than only in harness runs. Clients only look it up.
	{
		FActorSpawnParameters ChatParams;
		ChatParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<ALFChatRelay>(ALFChatRelay::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, ChatParams);
	}

	// Dynamic world events: one replicated director per server session (Aether Bloom: x2 ferrite
	// yield for a window). Clients only read its replicated flag for the HUD line.
	{
		FActorSpawnParameters EventParams;
		EventParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<ALFWorldEventDirector>(ALFWorldEventDirector::StaticClass(),
			FVector::ZeroVector, FRotator::ZeroRotator, EventParams);
	}

	// Test hook: -lfquitafter=<seconds> asks the engine to exit gracefully at that time so the
	// EndPlay flush paths (world save debounce) and menus can be exercised in any server session
	// (standalone, listen or -lfautotest). It used to sit after the -lfautotest early return, so a
	// normal session could never use it.
	float QuitAfterSeconds = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("lfquitafter="), QuitAfterSeconds) && QuitAfterSeconds > 0.f)
	{
		FTimerHandle QuitTimer;
		GetWorldTimerManager().SetTimer(QuitTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UE_LOG(LogLFGameplay, Log, TEXT("LF test hook: graceful exit requested by -lfquitafter."));
			FPlatformMisc::RequestExit(false);
		}), QuitAfterSeconds, false);
	}

	if (!FParse::Param(FCommandLine::Get(), TEXT("lfautotest")))
	{
		// Visual QA is a separate switch so a play session is never hijacked by a camera fly-through.
		if (FParse::Param(FCommandLine::Get(), TEXT("lfvisualqa")))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			World->SpawnActor<ALFVisualCapture>(ALFVisualCapture::StaticClass(),
				FVector::ZeroVector, FRotator::ZeroRotator, Params);
		}
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	World->SpawnActor<ALFAutoTestReporter>(ALFAutoTestReporter::StaticClass(),
		FVector::ZeroVector, FRotator::ZeroRotator, Params);

	// KI-024 per-login guard self-check: the persisted-position restore/save must accept the
	// playable volume and reject the out-of-world values observed in the field (Z ~98,650).
	{
		const bool bInBounds = ALivingFrontierCharacter::IsPositionInPlayableWorld(FVector(0.f, 0.f, 250.f));
		const bool bHighRejected = !ALivingFrontierCharacter::IsPositionInPlayableWorld(FVector(0.f, 0.f, 98650.f));
		const bool bLowRejected = !ALivingFrontierCharacter::IsPositionInPlayableWorld(FVector(0.f, 0.f, -2000.1f));
		const bool bNonFiniteRejected = !ALivingFrontierCharacter::IsPositionInPlayableWorld(
			FVector(TNumericLimits<float>::Max() * 2.f, 0.f, 250.f));
		const bool bAllPassed = bInBounds && bHighRejected && bLowRejected && bNonFiniteRejected;
		UE_LOG(LogLFGameplay, Log,
			TEXT("LF position guard self-check: %s (in-bounds=%d high-rejected=%d low-rejected=%d nonfinite-rejected=%d)"),
			bAllPassed ? TEXT("PASS") : TEXT("FAIL"), bInBounds, bHighRejected, bLowRejected, bNonFiniteRejected);
	}

}
