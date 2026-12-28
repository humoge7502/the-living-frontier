#include "LFWorldEventDirector.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "LFGameplay.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"

ALFWorldEventDirector::ALFWorldEventDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	// Replicated state owner (server) and one always-relevant actor so clients see the flag.
	bReplicates = true;
	bAlwaysRelevant = true;
	SetCanBeDamaged(false);
}

void ALFWorldEventDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFWorldEventDirector, bBloomActive);
}

ALFWorldEventDirector* ALFWorldEventDirector::Find(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	if (UWorld* World = WorldContextObject->GetWorld())
	{
		for (TActorIterator<ALFWorldEventDirector> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ALFWorldEventDirector::BeginPlay()
{
	Super::BeginPlay();
	// Test hook: -lfeventdelay=<seconds> moves the first bloom so the self-check harvest (about
	// 8 s after the session starts) falls inside it and the x2 yield path is exercised.
	float OverrideDelay = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("lfeventdelay="), OverrideDelay) && OverrideDelay > 0.f)
	{
		FirstBloomDelaySeconds = OverrideDelay;
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: first bloom delay overridden to %.1fs by the command line."), OverrideDelay);
	}
	// The timer restarts on every load; a reloaded session simply waits for its first bloom.
	NextBloomInSeconds = FirstBloomDelaySeconds;
}

void ALFWorldEventDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Timers are server-only; clients receive the flag by replication (OnRep_Bloom).
	if (!HasAuthority())
	{
		return;
	}

	if (bBloomActive)
	{
		BloomRemaining -= DeltaSeconds;
		if (BloomRemaining <= 0.f)
		{
			EndBloom();
		}
	}
	else
	{
		NextBloomInSeconds -= DeltaSeconds;
		if (NextBloomInSeconds <= 0.f)
		{
			BeginBloom();
		}
	}
}

void ALFWorldEventDirector::BeginBloom()
{
	bBloomActive = true;
	BloomRemaining = BloomDurationSeconds;
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Aether Bloom begins - ferrite yield x2 for %.0fs."), BloomDurationSeconds);
}

void ALFWorldEventDirector::EndBloom()
{
	bBloomActive = false;
	BloomRemaining = 0.f;
	NextBloomInSeconds = NextBloomIntervalSeconds;
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Aether Bloom ended - ferrite yield back to x1."));
}

void ALFWorldEventDirector::OnRep_Bloom()
{
	// Client-side notification only; the HUD reads IsBloomActive() each tick.
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: client sees Aether Bloom = %s."),
		bBloomActive ? TEXT("active") : TEXT("ended"));
}
