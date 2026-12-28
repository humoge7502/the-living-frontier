#include "LFNakamaClient.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HttpModule.h"
#include "IWebSocket.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "LFNetworking.h"
#include "Misc/Base64.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "WebSocketsModule.h"

namespace
{
	/** Serialises an FJsonObject to a compact string. */
	FString WriteJson(const TSharedRef<FJsonObject>& Object)
	{
		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Object, Writer);
		return Out;
	}

	/** Parses a JSON object; returns null on malformed input. */
	TSharedPtr<FJsonObject> ParseJsonObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (FJsonSerializer::Deserialize(Reader, Object) && Object.IsValid())
		{
			return Object;
		}
		return nullptr;
	}

	FString GetStringField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		FString Value;
		if (Object.IsValid())
		{
			Object->TryGetStringField(Field, Value);
		}
		return Value;
	}

	/**
	 * The account id of an authenticated session: the "uid" claim inside the JWT payload.
	 *
	 * The auth response in this Nakama version has no "user" object (the integration smoke test
	 * documents the same: only token/refresh_token/created), so reading user.id left UserId empty
	 * on every client. UserId is what trading names as the offerer's owner, so it must be real.
	 */
	FString UidFromToken(const FString& Token)
	{
		FString Header;
		FString Rest;
		if (!Token.Split(TEXT("."), &Header, &Rest))
		{
			return FString();
		}
		const int32 Dot = Rest.Find(TEXT("."));
		const FString Payload = Dot == INDEX_NONE ? Rest : Rest.Left(Dot);

		FString DecodedPayload;
		if (!FBase64::Decode(Payload, DecodedPayload, EBase64Mode::UrlSafe))
		{
			return FString();
		}
		return GetStringField(ParseJsonObject(DecodedPayload), TEXT("uid"));
	}

	bool GetBoolField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		bool Value = false;
		if (Object.IsValid())
		{
			Object->TryGetBoolField(Field, Value);
		}
		return Value;
	}

	int32 GetIntField(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
	{
		int32 Value = 0;
		if (Object.IsValid())
		{
			Object->TryGetNumberField(Field, Value);
		}
		return Value;
	}

	/** Fills the common verdict fields shared by every persistence RPC. */
	void ApplyVerdict(const TSharedPtr<FJsonObject>& Object, FLFNakamaRpcResult& Out)
	{
		Out.bServerOk = GetBoolField(Object, TEXT("ok"));
		Out.Error = GetStringField(Object, TEXT("error"));
		Out.Message = GetStringField(Object, TEXT("message"));
		Out.bApplied = GetBoolField(Object, TEXT("applied"));
		Out.bDuplicate = GetBoolField(Object, TEXT("duplicate"));
		Out.bFound = GetBoolField(Object, TEXT("found"));
		Out.StoredSeq = GetIntField(Object, TEXT("seq"));

		// A load response carries the document's seq inside `character` instead of at the root.
		if (Object.IsValid())
		{
			const TSharedPtr<FJsonObject>* Character = nullptr;
			if (Object->TryGetObjectField(TEXT("character"), Character) && Character && Character->IsValid())
			{
				Out.StoredSeq = GetIntField(*Character, TEXT("seq"));
			}
		}
	}

	/** Rejects documents that the backend would reject, so bad data never leaves the client. */
	bool IsDocLocallyValid(const FLFNakamaCharacterDoc& Doc, FString& OutError)
	{
		if (Doc.CharacterId.IsEmpty() || Doc.CharacterId.Len() > 40)
		{
			OutError = TEXT("characterId must be 1-40 characters");
			return false;
		}
		if (Doc.IdempotencyKey.IsEmpty() || Doc.IdempotencyKey.Len() > 40)
		{
			OutError = TEXT("idempotencyKey must be 1-40 characters");
			return false;
		}
		if (Doc.Seq < 1)
		{
			OutError = TEXT("seq must be >= 1");
			return false;
		}
		if (Doc.Inventory.Num() > 64)
		{
			OutError = TEXT("inventory exceeds 64 entries");
			return false;
		}
		TSet<FString> Seen;
		for (const FLFNakamaItemStack& Stack : Doc.Inventory)
		{
			if (Stack.Id.IsEmpty())
			{
				OutError = TEXT("inventory entry has an empty id");
				return false;
			}
			if (Stack.Count < 0)
			{
				OutError = TEXT("inventory entry count must not be negative");
				return false;
			}
			if (Seen.Contains(Stack.Id))
			{
				OutError = FString::Printf(TEXT("duplicate inventory id %s"), *Stack.Id);
				return false;
			}
			Seen.Add(Stack.Id);
		}

		// Mirror the backend's journal limits locally so a journal that would be rejected never
		// costs a round-trip, and so the failure names the real cause instead of a generic
		// server rejection. 128 is MAX_DISCOVERIES in Backend/nakama/index.js.
		if (Doc.Discoveries.Num() > 128)
		{
			OutError = TEXT("discovery journal exceeds 128 entries");
			return false;
		}
		TSet<FString> SeenSites;
		for (const FString& SiteId : Doc.Discoveries)
		{
			if (SiteId.IsEmpty() || SiteId.Len() > 40)
			{
				OutError = TEXT("discovery site id must be 1-40 characters");
				return false;
			}
			for (const TCHAR Ch : SiteId)
			{
				if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
				{
					OutError = FString::Printf(TEXT("discovery site id '%s' has an illegal character"), *SiteId);
					return false;
				}
			}
			if (SeenSites.Contains(SiteId))
			{
				OutError = FString::Printf(TEXT("duplicate discovery site id %s"), *SiteId);
				return false;
			}
			SeenSites.Add(SiteId);
		}
		return true;
	}
}

void ULFNakamaClient::Configure(const FString& InBaseUrl, const FString& InServerKey)
{
	BaseUrl = InBaseUrl;
	while (BaseUrl.EndsWith(TEXT("/")))
	{
		BaseUrl.LeftChopInline(1);
	}
	ServerKey = InServerKey;
}

void ULFNakamaClient::BeginDestroy()
{
	Disconnect();
	Super::BeginDestroy();
}

void ULFNakamaClient::Disconnect()
{
	if (Socket.IsValid())
	{
		Socket->Close();
		Socket.Reset();
	}
	bSocketConnected = false;
	PendingRpcs.Empty();
}

void ULFNakamaClient::AuthenticateAndConnect(const FString& Email, const FString& Password, FLFNakamaAuthDone OnDone)
{
	if (!FModuleManager::Get().IsModuleLoaded(TEXT("WebSockets")))
	{
		FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
	}

	// Guard the base URL. An empty or host-less base silently produced "http:/v2/..." which
	// libcurl reports as "Could not resolve host: v2" — a confusing failure a long way from the
	// real cause (missing config). Fail loudly and locally instead.
	if (!BaseUrl.Contains(TEXT("://")))
	{
		HandleAuthResponse(false,
			FString::Printf(TEXT("backend base url is not configured (got '%s')"), *BaseUrl), OnDone);
		return;
	}

	const FString Url = FString::Printf(
		TEXT("%s/v2/account/authenticate/email?create=true"), *BaseUrl);

	TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
	Request->SetStringField(TEXT("email"), Email);
	Request->SetStringField(TEXT("password"), Password);
	const FString Body = WriteJson(Request);

	const TSharedRef<IHttpRequest> Http = FHttpModule::Get().CreateRequest();
	Http->SetURL(Url);
	Http->SetVerb(TEXT("POST"));
	Http->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	// Nakama authenticates server-key calls with HTTP Basic "<key>:".
	const FString Credentials = ServerKey + TEXT(":");
	Http->SetHeader(TEXT("Authorization"), TEXT("Basic ") + FBase64::Encode(Credentials));
	Http->SetContentAsString(Body);

	TWeakObjectPtr<ULFNakamaClient> WeakThis(this);
	Http->OnProcessRequestComplete().BindLambda(
		[WeakThis, OnDone](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
		{
			ULFNakamaClient* Self = WeakThis.Get();
			if (!Self)
			{
				OnDone.ExecuteIfBound(false, TEXT("client destroyed"));
				return;
			}

			if (!bConnected || !Response.IsValid())
			{
				Self->HandleAuthResponse(false, TEXT("no response from backend"), OnDone);
				return;
			}
			if (Response->GetResponseCode() != 200)
			{
				Self->HandleAuthResponse(false,
					FString::Printf(TEXT("authentication failed (HTTP %d)"), Response->GetResponseCode()), OnDone);
				return;
			}

			const TSharedPtr<FJsonObject> Json = ParseJsonObject(Response->GetContentAsString());
			const FString Token = GetStringField(Json, TEXT("token"));
			if (Token.IsEmpty())
			{
				Self->HandleAuthResponse(false, TEXT("authentication returned no token"), OnDone);
				return;
			}

			Self->AuthToken = Token;
			if (Json.IsValid())
			{
				const TSharedPtr<FJsonObject>* User = nullptr;
				if (Json->TryGetObjectField(TEXT("user"), User) && User && User->IsValid())
				{
					Self->UserId = GetStringField(*User, TEXT("id"));
				}
			}
			if (Self->UserId.IsEmpty())
			{
				Self->UserId = UidFromToken(Token);
			}

			Self->ConnectSocket(OnDone);
		});

	if (!Http->ProcessRequest())
	{
		HandleAuthResponse(false, TEXT("could not start the authentication request"), OnDone);
	}
}

void ULFNakamaClient::HandleAuthResponse(bool bSuccess, const FString& Error, FLFNakamaAuthDone OnDone)
{
	if (!bSuccess)
	{
		UE_LOG(LogLFNetworking, Warning, TEXT("Nakama auth failed: %s"), *Error);
	}
	OnDone.ExecuteIfBound(bSuccess, Error);
}

void ULFNakamaClient::AuthenticateWithSession(const FString& InToken, const FString& InUserId, FLFNakamaAuthDone OnDone)
{
	if (!FModuleManager::Get().IsModuleLoaded(TEXT("WebSockets")))
	{
		FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
	}
	if (!BaseUrl.Contains(TEXT("://")))
	{
		HandleAuthResponse(false,
			FString::Printf(TEXT("backend base url is not configured (got '%s')"), *BaseUrl), OnDone);
		return;
	}
	if (InToken.IsEmpty())
	{
		HandleAuthResponse(false, TEXT("no account session token was provided"), OnDone);
		return;
	}

	Disconnect();
	AuthToken = InToken;
	UserId = InUserId.IsEmpty() ? UidFromToken(InToken) : InUserId;
	UE_LOG(LogLFNetworking, Log, TEXT("Nakama: joining an existing account session (user %s) without password."), *UserId);
	ConnectSocket(OnDone);
}

void ULFNakamaClient::ConnectSocket(FLFNakamaAuthDone OnDone)
{
	FString SocketUrl = BaseUrl;
	SocketUrl.ReplaceInline(TEXT("https://"), TEXT("wss://"));
	SocketUrl.ReplaceInline(TEXT("http://"), TEXT("ws://"));
	SocketUrl += FString::Printf(TEXT("/ws?token=%s&format=json"),
		*FGenericPlatformHttp::UrlEncode(AuthToken));

	Socket = FWebSocketsModule::Get().CreateWebSocket(SocketUrl, TEXT(""));

	TWeakObjectPtr<ULFNakamaClient> WeakThis(this);
	Socket->OnConnected().AddLambda([WeakThis, OnDone]()
	{
		if (ULFNakamaClient* Self = WeakThis.Get())
		{
			Self->bSocketConnected = true;
			UE_LOG(LogLFNetworking, Log, TEXT("Nakama realtime socket connected (user %s)."), *Self->UserId);
			OnDone.ExecuteIfBound(true, FString());
		}
	});

	Socket->OnConnectionError().AddLambda([WeakThis, OnDone](const FString& Error)
	{
		if (ULFNakamaClient* Self = WeakThis.Get())
		{
			Self->bSocketConnected = false;
			Self->HandleAuthResponse(false, FString::Printf(TEXT("socket error: %s"), *Error), OnDone);
		}
	});

	Socket->OnClosed().AddLambda([WeakThis](int32 Code, const FString& Reason, bool)
	{
		if (ULFNakamaClient* Self = WeakThis.Get())
		{
			Self->bSocketConnected = false;
			UE_LOG(LogLFNetworking, Warning, TEXT("Nakama socket closed (%d): %s"), Code, *Reason);
		}
	});

	Socket->OnMessage().AddLambda([WeakThis](const FString& Message)
	{
		if (ULFNakamaClient* Self = WeakThis.Get())
		{
			Self->HandleMessage(Message);
		}
	});

	Socket->Connect();
}

void ULFNakamaClient::CallRpc(const FString& RpcId, const FString& JsonPayload, FLFNakamaRpcDone OnDone)
{
	if (!bSocketConnected || !Socket.IsValid())
	{
		OnDone.ExecuteIfBound(false, TEXT("{\"error\":\"not_connected\",\"message\":\"realtime socket is not connected\"}"));
		return;
	}

	const FString CorrelationId = FString::Printf(TEXT("c%d"), NextCorrelationId++);
	PendingRpcs.Add(CorrelationId, OnDone);

	TSharedRef<FJsonObject> RpcObject = MakeShared<FJsonObject>();
	RpcObject->SetStringField(TEXT("id"), RpcId);
	RpcObject->SetStringField(TEXT("payload"), JsonPayload);

	TSharedRef<FJsonObject> Envelope = MakeShared<FJsonObject>();
	Envelope->SetStringField(TEXT("cid"), CorrelationId);
	Envelope->SetObjectField(TEXT("rpc"), RpcObject);

	Socket->Send(WriteJson(Envelope));
}

void ULFNakamaClient::HandleMessage(const FString& Message)
{
	const TSharedPtr<FJsonObject> Json = ParseJsonObject(Message);
	if (!Json.IsValid())
	{
		UE_LOG(LogLFNetworking, Warning, TEXT("Nakama sent unparseable frame: %s"), *Message.Left(200));
		return;
	}

	FString CorrelationId;
	if (!Json->TryGetStringField(TEXT("cid"), CorrelationId))
	{
		// Notifications (presence, match data) are not consumed yet; ignore without dropping the socket.
		return;
	}

	FLFNakamaRpcDone Callback;
	if (!PendingRpcs.RemoveAndCopyValue(CorrelationId, Callback))
	{
		return;
	}

	const TSharedPtr<FJsonObject>* ErrorObject = nullptr;
	if (Json->TryGetObjectField(TEXT("error"), ErrorObject) && ErrorObject && ErrorObject->IsValid())
	{
		Callback.ExecuteIfBound(false, WriteJson(ErrorObject->ToSharedRef()));
		return;
	}

	const TSharedPtr<FJsonObject>* RpcObject = nullptr;
	if (Json->TryGetObjectField(TEXT("rpc"), RpcObject) && RpcObject && RpcObject->IsValid())
	{
		FString Payload;
		(*RpcObject)->TryGetStringField(TEXT("payload"), Payload);
		Callback.ExecuteIfBound(true, Payload);
		return;
	}

	Callback.ExecuteIfBound(false, TEXT("{\"error\":\"malformed_response\",\"message\":\"no rpc field\"}"));
}

FString ULFNakamaClient::SerializeCharacterDoc(const FLFNakamaCharacterDoc& Doc)
{
	TSharedRef<FJsonObject> Position = MakeShared<FJsonObject>();
	Position->SetNumberField(TEXT("x"), Doc.Position.X);
	Position->SetNumberField(TEXT("y"), Doc.Position.Y);
	Position->SetNumberField(TEXT("z"), Doc.Position.Z);

	TArray<TSharedPtr<FJsonValue>> InventoryArray;
	InventoryArray.Reserve(Doc.Inventory.Num());
	for (const FLFNakamaItemStack& Stack : Doc.Inventory)
	{
		TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("id"), Stack.Id);
		Entry->SetNumberField(TEXT("count"), Stack.Count);
		InventoryArray.Add(MakeShared<FJsonValueObject>(Entry));
	}

	// Discovery journal: plain string array. The backend validates each id and rejects
	// duplicates, so it is written verbatim rather than de-duplicated here.
	TArray<TSharedPtr<FJsonValue>> DiscoveryArray;
	DiscoveryArray.Reserve(Doc.Discoveries.Num());
	for (const FString& SiteId : Doc.Discoveries)
	{
		DiscoveryArray.Add(MakeShared<FJsonValueString>(SiteId));
	}

	TArray<TSharedPtr<FJsonValue>> MissionArray;
	MissionArray.Reserve(Doc.Missions.Num());
	for (const FString& MissionId : Doc.Missions)
	{
		MissionArray.Add(MakeShared<FJsonValueString>(MissionId));
	}

	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("characterId"), Doc.CharacterId);
	Root->SetStringField(TEXT("idempotencyKey"), Doc.IdempotencyKey);
	Root->SetNumberField(TEXT("seq"), Doc.Seq);
	Root->SetNumberField(TEXT("economyRevision"), Doc.EconomyRevision);
	Root->SetStringField(TEXT("name"), Doc.CharacterName);
	Root->SetNumberField(TEXT("level"), Doc.Level);
	Root->SetNumberField(TEXT("xp"), Doc.Xp);
	Root->SetNumberField(TEXT("credits"), Doc.Credits);
	Root->SetBoolField(TEXT("hasScanner"), Doc.bHasScanner);
	Root->SetObjectField(TEXT("position"), Position);
	Root->SetArrayField(TEXT("inventory"), InventoryArray);
	Root->SetArrayField(TEXT("discoveries"), DiscoveryArray);
	Root->SetArrayField(TEXT("missions"), MissionArray);
	return WriteJson(Root);
}

bool ULFNakamaClient::DeserializeCharacterDoc(const FString& Json, FLFNakamaCharacterDoc& OutDoc)
{
	const TSharedPtr<FJsonObject> Root = ParseJsonObject(Json);
	if (!Root.IsValid())
	{
		return false;
	}

	FLFNakamaCharacterDoc Doc;
	Root->TryGetStringField(TEXT("characterId"), Doc.CharacterId);
	Root->TryGetStringField(TEXT("idempotencyKey"), Doc.IdempotencyKey);
	Root->TryGetStringField(TEXT("name"), Doc.CharacterName);
	Root->TryGetNumberField(TEXT("seq"), Doc.Seq);
	// Old documents have no economyRevision field; a normal save means revision 0.
	Root->TryGetNumberField(TEXT("economyRevision"), Doc.EconomyRevision);
	Root->TryGetNumberField(TEXT("level"), Doc.Level);
	Root->TryGetNumberField(TEXT("xp"), Doc.Xp);
	Root->TryGetNumberField(TEXT("credits"), Doc.Credits);
	Root->TryGetBoolField(TEXT("hasScanner"), Doc.bHasScanner);

	const TSharedPtr<FJsonObject>* Position = nullptr;
	if (Root->TryGetObjectField(TEXT("position"), Position) && Position && Position->IsValid())
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		(*Position)->TryGetNumberField(TEXT("x"), X);
		(*Position)->TryGetNumberField(TEXT("y"), Y);
		(*Position)->TryGetNumberField(TEXT("z"), Z);
		Doc.Position = FVector(X, Y, Z);
	}

	const TArray<TSharedPtr<FJsonValue>>* Inventory = nullptr;
	if (Root->TryGetArrayField(TEXT("inventory"), Inventory) && Inventory)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Inventory)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			if (Value.IsValid() && Value->TryGetObject(Entry) && Entry && Entry->IsValid())
			{
				FLFNakamaItemStack Stack;
				(*Entry)->TryGetStringField(TEXT("id"), Stack.Id);
				(*Entry)->TryGetNumberField(TEXT("count"), Stack.Count);
				Doc.Inventory.Add(Stack);
			}
		}
	}

	// A document written before the journal existed has no `discoveries` field at all; that is a
	// normal case (old save) and must deserialize to an empty journal, not fail the load.
	const TArray<TSharedPtr<FJsonValue>>* Discoveries = nullptr;
	if (Root->TryGetArrayField(TEXT("discoveries"), Discoveries) && Discoveries)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Discoveries)
		{
			FString SiteId;
			if (Value.IsValid() && Value->TryGetString(SiteId) && !SiteId.IsEmpty())
			{
				Doc.Discoveries.Add(SiteId);
			}
		}
	}

	// Old documents have no `missions` field; that is a normal save and means none completed.
	const TArray<TSharedPtr<FJsonValue>>* Missions = nullptr;
	if (Root->TryGetArrayField(TEXT("missions"), Missions) && Missions)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Missions)
		{
			FString MissionId;
			if (Value.IsValid() && Value->TryGetString(MissionId) && !MissionId.IsEmpty())
			{
				Doc.Missions.Add(MissionId);
			}
		}
	}

	if (Doc.CharacterId.IsEmpty())
	{
		return false;
	}
	OutDoc = Doc;
	return true;
}

FLFNakamaRpcResult ULFNakamaClient::ParseSaveResponse(const FString& Json)
{
	FLFNakamaRpcResult Result;
	const TSharedPtr<FJsonObject> Root = ParseJsonObject(Json);
	if (!Root.IsValid())
	{
		Result.Error = TEXT("malformed_response");
		Result.Message = TEXT("save response was not valid JSON");
		return Result;
	}
	Result.bTransportOk = true;
	ApplyVerdict(Root, Result);
	return Result;
}

FLFNakamaRpcResult ULFNakamaClient::ParseLoadResponse(const FString& Json, FLFNakamaCharacterDoc& OutDoc)
{
	FLFNakamaRpcResult Result;
	const TSharedPtr<FJsonObject> Root = ParseJsonObject(Json);
	if (!Root.IsValid())
	{
		Result.Error = TEXT("malformed_response");
		Result.Message = TEXT("load response was not valid JSON");
		return Result;
	}
	Result.bTransportOk = true;
	ApplyVerdict(Root, Result);

	if (Result.bFound)
	{
		const TSharedPtr<FJsonObject>* Character = nullptr;
		// The stored value arrives nested; re-serialise it so the same parser handles both shapes.
		if (Root->TryGetObjectField(TEXT("character"), Character) && Character && Character->IsValid())
		{
			DeserializeCharacterDoc(WriteJson(Character->ToSharedRef()), OutDoc);
		}
	}
	return Result;
}

void ULFNakamaClient::SaveCharacter(const FLFNakamaCharacterDoc& Doc, TFunction<void(const FLFNakamaRpcResult&)> OnDone)
{
	FString LocalError;
	if (!IsDocLocallyValid(Doc, LocalError))
	{
		FLFNakamaRpcResult Result;
		Result.bTransportOk = true; // we never left the client; the server was not asked
		Result.bServerOk = false;
		Result.Error = TEXT("client_validation_failed");
		Result.Message = LocalError;
		OnDone(Result);
		return;
	}

	CallRpc(TEXT("lf_save_character"), SerializeCharacterDoc(Doc),
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& Json)
		{
			FLFNakamaRpcResult Result = ULFNakamaClient::ParseSaveResponse(Json);
			if (!bTransportOk)
			{
				Result.bTransportOk = false;
			}
			OnDone(Result);
		}));
}

void ULFNakamaClient::LoadCharacter(const FString& CharacterId,
	TFunction<void(const FLFNakamaRpcResult&, const FLFNakamaCharacterDoc&)> OnDone)
{
	TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
	Request->SetStringField(TEXT("characterId"), CharacterId);

	CallRpc(TEXT("lf_load_character"), WriteJson(Request),
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& Json)
		{
			FLFNakamaCharacterDoc Doc;
			FLFNakamaRpcResult Result = ULFNakamaClient::ParseLoadResponse(Json, Doc);
			if (!bTransportOk)
			{
				Result.bTransportOk = false;
			}
			OnDone(Result, Doc);
		}));
}

FString ULFNakamaClient::SerializeWorldDoc(const FLFNakamaWorldDoc& Doc)
{
	TArray<TSharedPtr<FJsonValue>> Structures;
	Structures.Reserve(Doc.Structures.Num());
	for (const FLFNakamaStructure& Structure : Doc.Structures)
	{
		TSharedRef<FJsonObject> Position = MakeShared<FJsonObject>();
		Position->SetNumberField(TEXT("x"), Structure.Position.X);
		Position->SetNumberField(TEXT("y"), Structure.Position.Y);
		Position->SetNumberField(TEXT("z"), Structure.Position.Z);

		TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("id"), Structure.Id);
		Entry->SetStringField(TEXT("ownerId"), Structure.OwnerId);
		Entry->SetStringField(TEXT("founderName"), Structure.FounderName);
		Entry->SetObjectField(TEXT("position"), Position);
		Entry->SetNumberField(TEXT("yaw"), Structure.Yaw);
		Structures.Add(MakeShared<FJsonValueObject>(Entry));
	}

	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("idempotencyKey"), Doc.IdempotencyKey);
	Root->SetNumberField(TEXT("seq"), Doc.Seq);
	Root->SetArrayField(TEXT("structures"), Structures);
	return WriteJson(Root);
}

FLFNakamaRpcResult ULFNakamaClient::ParseWorldResponse(const FString& Json, FLFNakamaWorldDoc& OutDoc)
{
	FLFNakamaRpcResult Result;
	const TSharedPtr<FJsonObject> Root = ParseJsonObject(Json);
	if (!Root.IsValid())
	{
		Result.Error = TEXT("malformed_response");
		Result.Message = TEXT("world response was not valid JSON");
		return Result;
	}
	Result.bTransportOk = true;
	ApplyVerdict(Root, Result);

	Root->TryGetNumberField(TEXT("seq"), OutDoc.Seq);

	const TArray<TSharedPtr<FJsonValue>>* Structures = nullptr;
	if (Root->TryGetArrayField(TEXT("structures"), Structures) && Structures)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Structures)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			if (!Value.IsValid() || !Value->TryGetObject(Entry) || !Entry || !Entry->IsValid())
			{
				continue;
			}
			FLFNakamaStructure Structure;
			(*Entry)->TryGetStringField(TEXT("id"), Structure.Id);
			(*Entry)->TryGetStringField(TEXT("ownerId"), Structure.OwnerId);
			(*Entry)->TryGetStringField(TEXT("founderName"), Structure.FounderName);
			(*Entry)->TryGetNumberField(TEXT("yaw"), Structure.Yaw);

			const TSharedPtr<FJsonObject>* Position = nullptr;
			if ((*Entry)->TryGetObjectField(TEXT("position"), Position) && Position && Position->IsValid())
			{
				double X = 0.0, Y = 0.0, Z = 0.0;
				(*Position)->TryGetNumberField(TEXT("x"), X);
				(*Position)->TryGetNumberField(TEXT("y"), Y);
				(*Position)->TryGetNumberField(TEXT("z"), Z);
				Structure.Position = FVector(X, Y, Z);
			}
			if (!Structure.Id.IsEmpty())
			{
				OutDoc.Structures.Add(Structure);
			}
		}
	}
	return Result;
}

void ULFNakamaClient::SaveWorld(const FLFNakamaWorldDoc& Doc, TFunction<void(const FLFNakamaRpcResult&)> OnDone)
{
	// Local pre-flight: the backend caps structures at 200 and rejects the whole document, so a
	// payload that cannot succeed should fail here with a clear cause instead of costing a
	// round-trip and a rejected save.
	if (Doc.Structures.Num() > 200)
	{
		FLFNakamaRpcResult Result;
		Result.bTransportOk = true;
		Result.Error = TEXT("client_validation_failed");
		Result.Message = TEXT("world structure list exceeds 200 entries");
		OnDone(Result);
		return;
	}

	CallRpc(TEXT("lf_save_world"), SerializeWorldDoc(Doc),
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& Json)
		{
			FLFNakamaRpcResult Result = ULFNakamaClient::ParseSaveResponse(Json);
			if (!bTransportOk)
			{
				Result.bTransportOk = false;
			}
			OnDone(Result);
		}));
}

void ULFNakamaClient::LoadWorld(TFunction<void(const FLFNakamaRpcResult&, const FLFNakamaWorldDoc&)> OnDone)
{
	CallRpc(TEXT("lf_load_world"), TEXT("{}"),
		FLFNakamaRpcDone::CreateLambda([OnDone](bool bTransportOk, const FString& Json)
		{
			FLFNakamaWorldDoc Doc;
			FLFNakamaRpcResult Result = ULFNakamaClient::ParseWorldResponse(Json, Doc);
			if (!bTransportOk)
			{
				Result.bTransportOk = false;
			}
			OnDone(Result, Doc);
		}));
}
