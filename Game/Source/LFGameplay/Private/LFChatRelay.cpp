#include "LFChatRelay.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "LFGameplay.h"
#include "LivingFrontierCharacter.h"
#include "Net/UnrealNetwork.h"

ALFChatRelay::ALFChatRelay()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
}

void ALFChatRelay::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFChatRelay, Lines);
	DOREPLIFETIME(ALFChatRelay, Revision);
	DOREPLIFETIME(ALFChatRelay, AcceptedCount);
	DOREPLIFETIME(ALFChatRelay, RefusedCount);
}

ALFChatRelay* ALFChatRelay::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ALFChatRelay> It(const_cast<UWorld*>(World)); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

FString ALFChatRelay::Normalize(const FString& RawText)
{
	FString Collapsed;
	Collapsed.Reserve(RawText.Len());

	bool bPendingSpace = false;
	for (const TCHAR Ch : RawText)
	{
		// Control characters (newline, tab, carriage return) all become ordinary separators, so a
		// message can never render as more than one line or forge a second speaker prefix.
		const bool bIsSpace = FChar::IsWhitespace(Ch) || Ch == TEXT('\0') || Ch == TEXT('\r') || Ch == TEXT('\n');
		if (bIsSpace)
		{
			// Leading spaces are dropped and runs collapse: "  a   b " becomes "a b".
			bPendingSpace = Collapsed.Len() > 0;
			continue;
		}
		if (bPendingSpace)
		{
			Collapsed.AppendChar(TEXT(' '));
			bPendingSpace = false;
		}
		Collapsed.AppendChar(Ch);
	}

	return Collapsed;
}

bool ALFChatRelay::Submit(ALivingFrontierCharacter* Speaker, const FString& RawText)
{
	if (!HasAuthority() || !Speaker || !GetWorld())
	{
		return false;
	}

	// Refuse the oversized message on its raw length first: normalising a megabyte string to find
	// out it was too long would make the check itself the attack.
	if (RawText.Len() > MaxWireLength)
	{
		++RefusedCount;
		UE_LOG(LogLFGameplay, Log, TEXT("LF Chat: refused an oversized message from '%s' (%d chars, limit %d)."),
			*Speaker->GetName(), RawText.Len(), MaxWireLength);
		return false;
	}

	const FString Normalized = Normalize(RawText);
	if (Normalized.IsEmpty())
	{
		++RefusedCount;
		return false;
	}
	if (Normalized.Len() > MaxMessageLength)
	{
		++RefusedCount;
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (const double* Last = LastSubmitSeconds.Find(TWeakObjectPtr<ALivingFrontierCharacter>(Speaker)))
	{
		if (Now - *Last < MinIntervalSeconds)
		{
			++RefusedCount;
			return false;
		}
	}
	LastSubmitSeconds.Add(TWeakObjectPtr<ALivingFrontierCharacter>(Speaker), Now);

	const APlayerState* State = Speaker->GetPlayerState();
	const FString SpeakerName = (State && !State->GetPlayerName().IsEmpty())
		? State->GetPlayerName()
		: Speaker->GetName();

	FLFChatLine Line;
	Line.Speaker = SpeakerName;
	Line.Text = Normalized;
	Line.Seq = AcceptedCount + 1;

	Lines.Add(Line);

	// Keep the replicated array bounded: chat history is a view, not a log. The full transcript
	// belongs in a backend archive, which is a later task rather than an unbounded replication cost.
	while (Lines.Num() > MaxRetainedLines)
	{
		Lines.RemoveAt(0);
	}

	++AcceptedCount;
	++Revision;

	UE_LOG(LogLFGameplay, Log, TEXT("LF Chat: [%s] %s"), *SpeakerName, *Normalized);
	return true;
}

bool ALFChatRelay::AnnounceSystem(const FString& RawText)
{
	if (!HasAuthority() || !GetWorld())
	{
		return false;
	}
	// World announcements are written by the server only, so there is no speaker to validate
	// and no per-player rate limit to apply; the text is normalised and bounded like any line.
	FString Normalized = Normalize(RawText);
	if (Normalized.IsEmpty())
	{
		return false;
	}
	if (Normalized.Len() > MaxMessageLength)
	{
		Normalized = Normalized.Left(MaxMessageLength);
	}

	FLFChatLine Line;
	Line.Speaker = TEXT("FRONTIER");
	Line.Text = Normalized;
	Line.Seq = AcceptedCount + 1;
	Lines.Add(Line);
	while (Lines.Num() > MaxRetainedLines)
	{
		Lines.RemoveAt(0);
	}
	++AcceptedCount;
	++Revision;

	UE_LOG(LogLFGameplay, Log, TEXT("LF Chat: [SYSTEM] %s"), *Normalized);
	return true;
}
