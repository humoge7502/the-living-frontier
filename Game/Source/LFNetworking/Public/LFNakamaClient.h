#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LFNakamaTypes.h"
#include "LFNakamaClient.generated.h"

class IWebSocket;

DECLARE_DELEGATE_TwoParams(FLFNakamaAuthDone, bool /*bSuccess*/, const FString& /*Error*/);
DECLARE_DELEGATE_TwoParams(FLFNakamaRpcDone, bool /*bTransportOk*/, const FString& /*JsonPayload*/);

/**
 * Nakama transport for THE LIVING FRONTIER.
 *
 * Transport choice (verified 2026-12-26): authentication goes over HTTP, RPCs go over the
 * realtime WebSocket. The HTTP /v2/rpc/{id} gateway in the pinned Nakama 3.24.0 container
 * answers "RPC ID must be set" for every id, including valid ones, so it cannot be used.
 * The WebSocket RPC path is the same one the shipped integration test exercises.
 *
 * The client never decides gameplay values: it only serialises server state and asks the
 * backend to persist it.
 */
UCLASS()
class LFNETWORKING_API ULFNakamaClient : public UObject
{
	GENERATED_BODY()

public:
	virtual void BeginDestroy() override;

	/** base url like http://127.0.0.1:7350, plus the server key used for authentication. */
	void Configure(const FString& InBaseUrl, const FString& InServerKey);

	/** Authenticates (creating the account on first run), then opens the realtime socket. */
	void AuthenticateAndConnect(const FString& Email, const FString& Password, FLFNakamaAuthDone OnDone);

	/**
	 * Opens the realtime socket using a session token that was obtained elsewhere (the front-end
	 * account screen authenticates over HTTP once, then the game server joins that same session).
	 * Does not contact the authentication endpoint and does not need the password.
	 * InUserId may be empty; it is then read from the token's "uid" claim.
	 */
	void AuthenticateWithSession(const FString& InToken, const FString& InUserId, FLFNakamaAuthDone OnDone);

	/**
	 * Sends an RPC. Callbacks fire on the game thread. Safe to call only once authenticated;
	 * otherwise the callback fires with bTransportOk=false and an explanatory payload.
	 */
	void CallRpc(const FString& RpcId, const FString& JsonPayload, FLFNakamaRpcDone OnDone);

	/** Persists a character document. */
	void SaveCharacter(const FLFNakamaCharacterDoc& Doc, TFunction<void(const FLFNakamaRpcResult&)> OnDone);

	/** Loads a character document. On success OutDoc holds the stored state. */
	void LoadCharacter(const FString& CharacterId,
		TFunction<void(const FLFNakamaRpcResult&, const FLFNakamaCharacterDoc&)> OnDone);

	/**
	 * Persists the shared world document (player-built structures).
	 *
	 * Separate from SaveCharacter because world state belongs to the frontier, not to whichever
	 * player happened to save: the backend stores it under the system account, so two players
	 * building in the same region cannot overwrite each other's saves.
	 */
	void SaveWorld(const FLFNakamaWorldDoc& Doc, TFunction<void(const FLFNakamaRpcResult&)> OnDone);

	/** Loads the shared world document. On success OutDoc holds the stored structures. */
	void LoadWorld(TFunction<void(const FLFNakamaRpcResult&, const FLFNakamaWorldDoc&)> OnDone);

	void Disconnect();

	bool IsConnected() const { return bSocketConnected; }
	bool IsAuthenticated() const { return !AuthToken.IsEmpty(); }

	/**
	 * The authenticated account id (Nakama uid) for this client's session, or empty before auth.
	 *
	 * Exposed for in-game trading: the trade RPCs are scoped to the authenticated account, and
	 * the game server needs the offerer's uid to name them as the owner when the counterparty
	 * accepts. Read-only; nothing may write it.
	 */
	const FString& GetUserId() const { return UserId; }
	const FString& GetAuthToken() const { return AuthToken; }

	/** Exposed for tests: the exact JSON this client would send for a document. */
	static FString SerializeCharacterDoc(const FLFNakamaCharacterDoc& Doc);
	static bool DeserializeCharacterDoc(const FString& Json, FLFNakamaCharacterDoc& OutDoc);
	static FLFNakamaRpcResult ParseSaveResponse(const FString& Json);
	static FLFNakamaRpcResult ParseLoadResponse(const FString& Json, FLFNakamaCharacterDoc& OutDoc);
	static FString SerializeWorldDoc(const FLFNakamaWorldDoc& Doc);
	static FLFNakamaRpcResult ParseWorldResponse(const FString& Json, FLFNakamaWorldDoc& OutDoc);

private:
	void HandleAuthResponse(bool bSuccess, const FString& Error, FLFNakamaAuthDone OnDone);
	void ConnectSocket(FLFNakamaAuthDone OnDone);
	void HandleMessage(const FString& Message);

	FString BaseUrl;
	FString ServerKey;
	FString AuthToken;
	FString UserId;

	TSharedPtr<IWebSocket> Socket;
	bool bSocketConnected = false;

	/** Correlation id -> pending callback. */
	TMap<FString, FLFNakamaRpcDone> PendingRpcs;
	int32 NextCorrelationId = 1;
};
