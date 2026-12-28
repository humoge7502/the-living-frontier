#include "LFWorldEventDirector.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "LFChatRelay.h"
#include "LFGameplay.h"
#include "LFSettlementRegistry.h"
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
	DOREPLIFETIME(ALFWorldEventDirector, bSalvageRushActive);
	// Remaining-time clocks so clients can show a countdown (HUD). They are small floats that
	// change once per tick on the server and replicate as ordinary replicated properties.
	DOREPLIFETIME(ALFWorldEventDirector, BloomRemaining);
	DOREPLIFETIME(ALFWorldEventDirector, SalvageRemaining);
	DOREPLIFETIME(ALFWorldEventDirector, NextBloomInSeconds);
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
		bTestOverride = true;
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: first bloom delay overridden to %.1fs by the command line."), OverrideDelay);
	}
	// The timer restarts on every load; a reloaded session simply waits for its first bloom.
	// Test hook: shorten the gap between events so the rotation (Bloom -> Salvage Rush) can be
	// observed inside a short verification run.
	float OverrideInterval = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("lfeventinterval="), OverrideInterval) && OverrideInterval > 0.f)
	{
		NextBloomIntervalSeconds = OverrideInterval;
		bTestOverride = true;
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: event interval overridden to %.1fs by the command line."), OverrideInterval);
	}
	// Test hook: -lfeventstart=1 makes the first event a Salvage Rush so the credit-doubling path
	// can be exercised in a short verification run.
	int32 StartIndex = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("lfeventstart="), StartIndex) && StartIndex == 1)
	{
		bNextEventIsSalvage = true;
		bTestOverride = true;
	}
	// Verification runs must be deterministic regardless of the persisted event snapshot: a
	// countdown stored by an earlier run can postpone the first event beyond the harness window
	// (the world-event chat announcement gate then sees no announcement - observed on 2026-12-28:
	// a restored schedule "next event in 148s" passed the 100 s run without an event). -lfautotest
	// therefore uses the default first-event schedule and ignores a stored snapshot, like the
	// explicit -lfevent* overrides. Normal sessions still restore the persisted schedule.
	if (FParse::Param(FCommandLine::Get(), TEXT("lfautotest")))
	{
		bTestOverride = true;
	}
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
	else if (bSalvageRushActive)
	{
		SalvageRemaining -= DeltaSeconds;
		if (SalvageRemaining <= 0.f)
		{
			EndSalvage();
		}
	}
	else
	{
		NextBloomInSeconds -= DeltaSeconds;
		if (NextBloomInSeconds <= 0.f)
		{
			if (bNextEventIsSalvage)
			{
				BeginSalvage();
			}
			else
			{
				BeginBloom();
			}
		}
	}
}

void ALFWorldEventDirector::BeginBloom()
{
	bBloomActive = true;
	BloomRemaining = BloomDurationSeconds;
	bNextEventIsSalvage = false;
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Aether Bloom begins - ferrite yield x2 for %.0fs."), BloomDurationSeconds);
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->AnnounceSystem(FString::Printf(TEXT("Aether Bloom has begun - ferrite yield x2 for %.0f s."), BloomDurationSeconds));
	}
	RequestWorldSaveForEvent();
}

void ALFWorldEventDirector::EndBloom()
{
	bBloomActive = false;
	BloomRemaining = 0.f;
	NextBloomInSeconds = NextBloomIntervalSeconds;
	bNextEventIsSalvage = true;
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Aether Bloom ended - ferrite yield back to x1."));
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->AnnounceSystem(TEXT("Aether Bloom has ended - ferrite yield is back to normal."));
	}
	RequestWorldSaveForEvent();
}

void ALFWorldEventDirector::OnRep_Bloom()
{
	// Client-side notification only; the HUD reads IsBloomActive() each tick.
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: client sees Aether Bloom = %s."),
		bBloomActive ? TEXT("active") : TEXT("ended"));
}

void ALFWorldEventDirector::BeginSalvage()
{
	bSalvageRushActive = true;
	SalvageRemaining = BloomDurationSeconds;
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Salvage Rush begins - harvest credits x2 for %.0fs."), BloomDurationSeconds);
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->AnnounceSystem(FString::Printf(TEXT("Salvage Rush has begun - harvest credits x2 for %.0f s."), BloomDurationSeconds));
	}
	RequestWorldSaveForEvent();
}

void ALFWorldEventDirector::EndSalvage()
{
	bSalvageRushActive = false;
	SalvageRemaining = 0.f;
	NextBloomInSeconds = NextBloomIntervalSeconds;
	bNextEventIsSalvage = false;
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: Salvage Rush ended - harvest credits back to x1."));
	if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
	{
		Relay->AnnounceSystem(TEXT("Salvage Rush has ended - harvest credits are back to normal."));
	}
	RequestWorldSaveForEvent();
}

FString ALFWorldEventDirector::GetPersistentKind() const
{
	if (bBloomActive)
	{
		return TEXT("bloom");
	}
	if (bSalvageRushActive)
	{
		return TEXT("salvage");
	}
	return TEXT("none");
}

float ALFWorldEventDirector::GetPersistentRemaining() const
{
	if (bBloomActive)
	{
		return FMath::Max(0.f, BloomRemaining);
	}
	if (bSalvageRushActive)
	{
		return FMath::Max(0.f, SalvageRemaining);
	}
	return 0.f;
}

float ALFWorldEventDirector::GetPersistentNextIn() const
{
	return (bBloomActive || bSalvageRushActive) ? 0.f : FMath::Max(0.f, NextBloomInSeconds);
}

void ALFWorldEventDirector::RestorePersistentState(const FString& Kind, float Remaining, float NextIn, bool bNextIsSalvage)
{
	if (!HasAuthority())
	{
		return;
	}
	if (bTestOverride)
	{
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: stored schedule ignored because a -lfevent* test override is active."));
		return;
	}

	if (Kind == TEXT("bloom"))
	{
		bBloomActive = true;
		bSalvageRushActive = false;
		BloomRemaining = FMath::Clamp(Remaining, 1.f, BloomDurationSeconds);
		bNextEventIsSalvage = true;
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: restored Aether Bloom with %.0fs remaining."), BloomRemaining);
		if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
		{
			Relay->AnnounceSystem(FString::Printf(TEXT("Aether Bloom is underway - %.0f s remaining."), BloomRemaining));
		}
	}
	else if (Kind == TEXT("salvage"))
	{
		bBloomActive = false;
		bSalvageRushActive = true;
		SalvageRemaining = FMath::Clamp(Remaining, 1.f, BloomDurationSeconds);
		bNextEventIsSalvage = false;
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: restored Salvage Rush with %.0fs remaining."), SalvageRemaining);
		if (ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld()))
		{
			Relay->AnnounceSystem(FString::Printf(TEXT("Salvage Rush is underway - %.0f s remaining."), SalvageRemaining));
		}
	}
	else
	{
		bBloomActive = false;
		bSalvageRushActive = false;
		SalvageRemaining = 0.f;
		BloomRemaining = 0.f;
		NextBloomInSeconds = FMath::Clamp(NextIn, 0.f, 86400.f);
		bNextEventIsSalvage = bNextIsSalvage;
		UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: restored schedule - next event in %.0fs (%s)."),
			NextBloomInSeconds, bNextEventIsSalvage ? TEXT("Salvage Rush") : TEXT("Aether Bloom"));
	}
}

void ALFWorldEventDirector::RequestWorldSaveForEvent()
{
	if (ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld()))
	{
		Registry->RequestWorldSave();
	}
}

void ALFWorldEventDirector::OnRep_Salvage()
{
	UE_LOG(LogLFGameplay, Log, TEXT("LF WorldEvent: client sees Salvage Rush = %s."),
		bSalvageRushActive ? TEXT("active") : TEXT("ended"));
}
