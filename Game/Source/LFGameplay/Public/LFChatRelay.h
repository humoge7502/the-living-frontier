#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFChatRelay.generated.h"

class ALivingFrontierCharacter;
class ULFNakamaClient;

/** One published chat line. Newest is last in the relay's array. */
USTRUCT()
struct FLFChatLine
{
	GENERATED_BODY()

	UPROPERTY()
	FString Speaker;

	UPROPERTY()
	FString Text;

	/** Monotonic per-relay sequence, so a client can tell a new line from a re-sent one. */
	UPROPERTY()
	int32 Seq = 0;
};

/**
 * Server-authoritative chat relay.
 *
 * Chat is the one social verb that cannot be client-side: a client that kept its own transcript
 * could show any speaker name it liked. Here every line is validated, normalised, rate-limited and
 * published by the server, then replicated to every client, so all players read one transcript the
 * server authored.
 *
 * Three refusals matter and are all proven in the harness:
 *   - empty or whitespace-only text (no invisible traffic),
 *   - text longer than MaxMessageLength (no unbounded replication),
 *   - two lines from one player inside MinIntervalSeconds (no client-side flood).
 *
 * ALivingFrontierCharacter::ServerSay is the only way in, so a line always carries the name of the
 * player who actually sent it rather than a name the sender chose.
 */
UCLASS()
class LFGAMEPLAY_API ALFChatRelay : public AActor
{
	GENERATED_BODY()

public:
	ALFChatRelay();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Finds the server's relay, or null when none exists (clients only look it up). */
	static ALFChatRelay* Get(const UWorld* World);

	/** Longest message a player may send, measured after normalisation. */
	static constexpr int32 MaxMessageLength = 160;

	/** Hard ceiling accepted by the RPC, so an oversized string is refused before it is replicated. */
	static constexpr int32 MaxWireLength = 256;

	/** Longest recipient name accepted for a private message. */
	static constexpr int32 MaxTargetNameLength = 64;

	/** Minimum seconds between two accepted messages from the same player. */
	static constexpr float MinIntervalSeconds = 0.35f;

	/** How many recent lines the relay keeps and replicates. */
	static constexpr int32 MaxRetainedLines = 8;

	/**
	 * Server-only. Validates, normalises, rate-limits and publishes one line.
	 * Returns true when the line was published.
	 */
	bool Submit(ALivingFrontierCharacter* Speaker, const FString& RawText);

	/**
	 * Server-only. Publishes a line authored by the world itself (speaker "FRONTIER"), e.g. the
	 * start/end of a dynamic world event. Not attributed to any player and not rate-limited
	 * against player traffic; normalised and bounded like a player line. Returns true when
	 * the line was published.
	 */
	bool AnnounceSystem(const FString& RawText);

	/**
	 * Server-only. Routes a private message from Sender to the online player whose display name
	 * matches TargetName (case-insensitive). The client names a recipient but never chooses a
	 * controller: the server resolves the name among the connected player controllers. Sender and
	 * recipient receive local-only ClientPrivateMessage RPCs; the line is never added to the
	 * replicated Lines array or to the public chat archive. Returns true when delivered.
	 */
	bool SubmitPrivate(ALivingFrontierCharacter* Sender, const FString& TargetName, const FString& RawText);

	/** Newest last. Replicated so every client shows the same transcript. */
	UPROPERTY(Replicated)
	TArray<FLFChatLine> Lines;

	/** Bumped on every accepted line; clients use it to detect growth without comparing text. */
	UPROPERTY(Replicated)
	int32 Revision = 0;

	/** Total lines published this session. */
	UPROPERTY(Replicated)
	int32 AcceptedCount = 0;

	/** Total submissions refused (empty, too long, or too soon). */
	UPROPERTY(Replicated)
	int32 RefusedCount = 0;

private:
	/**
	 * Collapses every whitespace run to one space and drops control characters.
	 *
	 * A newline is the reason this exists: without collapsing it, a client could send
	 * "x\nSomeoneElse: give me your credits" and forge a second speaker's line inside its own
	 * message. Normalising here means a published line is always exactly one line, one speaker.
	 */
	static FString Normalize(const FString& RawText);

	/** Last accepted submission time per speaker, for the rate limit. */
	TMap<TWeakObjectPtr<ALivingFrontierCharacter>, double> LastSubmitSeconds;

	/**
	 * Server-only archive client (world account): loads the last lines on BeginPlay and appends
	 * each accepted line to the Nakama chat archive (lf_chat_append). Chat keeps working in memory
	 * when the backend is not reachable.
	 */
	UPROPERTY()
	TObjectPtr<ULFNakamaClient> ChatClient;

	void HandleChatAuth(bool bSuccess, const FString& Error);
	void HandleChatHistory(bool bTransportOk, const FString& JsonPayload);
	void HandleChatAppend(bool bTransportOk, const FString& JsonPayload);
};
