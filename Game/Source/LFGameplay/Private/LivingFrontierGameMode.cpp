#include "LivingFrontierGameMode.h"

#include "Engine/World.h"
#include "LFAutoTestReporter.h"
#include "LFChatRelay.h"
#include "LFLandingHUD.h"
#include "LFPlayerController.h"
#include "LFTradeSession.h"
#include "LFVisualCapture.h"
#include "LivingFrontierCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ALivingFrontierGameMode::ALivingFrontierGameMode()
{
	DefaultPawnClass = ALivingFrontierCharacter::StaticClass();
	HUDClass = ALFLandingHUD::StaticClass();
	PlayerControllerClass = ALFPlayerController::StaticClass();
}

AActor* ALivingFrontierGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	AActor* Start = Super::ChoosePlayerStart_Implementation(Player);
	if (Start && Start->GetActorLocation().Z > 20000.f)
	{
		// KI-024 root-cause guard: the map's PlayerStart sits far above the playable world, so a
		// fresh pawn spawned in free fall and only the server's recovery caught it. Clamp to the
		// basin floor instead of relying on the safety net.
		const float WasZ = Start->GetActorLocation().Z;
		Start->SetActorLocation(FVector(0.f, 0.f, 150.f));
		UE_LOG(LogTemp, Warning, TEXT("LF spawn: PlayerStart was above the playable world (Z=%.0f); clamped to basin spawn."), WasZ);
	}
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
}
