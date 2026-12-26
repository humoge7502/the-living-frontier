#include "LivingFrontierGameMode.h"

#include "Engine/World.h"
#include "LFAutoTestReporter.h"
#include "LFLandingHUD.h"
#include "LFVisualCapture.h"
#include "LivingFrontierCharacter.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ALivingFrontierGameMode::ALivingFrontierGameMode()
{
	DefaultPawnClass = ALivingFrontierCharacter::StaticClass();
	HUDClass = ALFLandingHUD::StaticClass();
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
