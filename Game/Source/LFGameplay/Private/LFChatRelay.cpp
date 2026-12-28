#include "LFChatRelay.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "LFBackendConfig.h"
#include "LFGameplay.h"
#include "LFNakamaClient.h"
#include "LFPersistenceComponent.h"
#include "LivingFrontierCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

ALFChatRelay::ALFChatRelay()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
}

void ALFChatRelay::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		return;
	}
	const ULFBackendConfig* Config = GetDefault<ULFBackendConfig>();
	if (!Config || !Config->bEnablePersistence)
	{
		return;
	}
	const FString BaseUrl = Config->BuildBaseUrl();
	if (BaseUrl.IsEmpty())
	{
		return;
	}
	ChatClient = NewObject<ULFNakamaClient>(this);
	ChatClient->Configure(BaseUrl, Config->NakamaServerKey);
	const FString WorldEmail = ULFPersistenceComponent::MakeAccountEmail(TEXT("world_main"), Config->DevEmailDomain);
	ChatClient->AuthenticateAndConnect(WorldEmail, Config->DevPassword,
		FLFNakamaAuthDone::CreateUObject(this, &ALFChatRelay::HandleChatAuth));
}

void ALFChatRelay::HandleChatAuth(bool bSuccess, const FString& Error)
{
	if (!bSuccess)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Chat: archive offline (%s); chat still works in memory."), *Error);
		return;
	}
	ChatClient->CallRpc(TEXT("lf_chat_load"), TEXT("{}"),
		FLFNakamaRpcDone::CreateUObject(this, &ALFChatRelay::HandleChatHistory));
}

void ALFChatRelay::HandleChatHistory(bool bTransportOk, const FString& JsonPayload)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonPayload);
	if (!bTransportOk || !FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Chat: could not read the chat archive response; starting with a live-only transcript."));
		return;
	}
	bool bOk = false;
	Root->TryGetBoolField(TEXT("ok"), bOk);
	if (!bOk)
	{
		FString Error;
		Root->TryGetStringField(TEXT("error"), Error);
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Chat: archive load refused (%s); chat still works in memory."), *Error);
		return;
	}
	int32 ArchiveSeq = 0;
	Root->TryGetNumberField(TEXT("seq"), ArchiveSeq);

	TArray<FLFChatLine> Restored;
	const TArray<TSharedPtr<FJsonValue>>* Messages = nullptr;
	if (Root->TryGetArrayField(TEXT("messages"), Messages) && Messages)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Messages)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			if (!Value.IsValid() || !Value->TryGetObject(Entry) || !Entry || !Entry->IsValid())
			{
				continue;
			}
			FLFChatLine Line;
			(*Entry)->TryGetStringField(TEXT("speaker"), Line.Speaker);
			(*Entry)->TryGetStringField(TEXT("text"), Line.Text);
			(*Entry)->TryGetNumberField(TEXT("seq"), Line.Seq);
			if (!Line.Speaker.IsEmpty() && !Line.Text.IsEmpty())
			{
				Restored.Add(Line);
			}
		}
	}
	if (Restored.Num() > 0)
	{
		while (Restored.Num() > MaxRetainedLines)
		{
			Restored.RemoveAt(0);
		}
		Lines = Restored;
		++Revision;
	}
	AcceptedCount = FMath::Max(AcceptedCount, ArchiveSeq);
	UE_LOG(LogLFGameplay, Log, TEXT("LF Chat: restored %d archived line(s) from the chat archive (seq %d)."),
		Restored.Num(), ArchiveSeq);
}

void ALFChatRelay::HandleChatAppend(bool bTransportOk, const FString& JsonPayload)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonPayload);
	bool bOk = false;
	if (bTransportOk && FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
	{
		Root->TryGetBoolField(TEXT("ok"), bOk);
	}
	if (!bOk)
	{
		FString Error;
		if (Root.IsValid())
		{
			Root->TryGetStringField(TEXT("error"), Error);
		}
		UE_LOG(LogLFGameplay, Warning, TEXT("LF Chat: archive append failed (%s); the line was still replicated live."),
			Error.IsEmpty() ? TEXT("transport") : *Error);
	}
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

	// Archive the accepted line (best effort; live chat never blocks on the backend). The backend
	// re-validates shape/length and keeps the newest 200 lines under the game server account.
	if (ChatClient && ChatClient->IsAuthenticated())
	{
		TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
		Request->SetStringField(TEXT("speaker"), SpeakerName);
		Request->SetStringField(TEXT("text"), Normalized);
		FString Payload;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
		FJsonSerializer::Serialize(Request, Writer);
		ChatClient->CallRpc(TEXT("lf_chat_append"), Payload,
			FLFNakamaRpcDone::CreateUObject(this, &ALFChatRelay::HandleChatAppend));
	}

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
