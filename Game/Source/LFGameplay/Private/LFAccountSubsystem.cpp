#include "LFAccountSubsystem.h"

#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "LFBackendConfig.h"
#include "LFGameplay.h"
#include "LFNakamaClient.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	bool IsSafeCharacterId(const FString& Value)
	{
		if (Value.IsEmpty() || Value.Len() > 40)
		{
			return false;
		}
		for (const TCHAR Ch : Value)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-'))
			{
				return false;
			}
		}
		return true;
	}

	TSharedPtr<FJsonObject> ParseObject(const FString& Text)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Object);
		return Object;
	}

	FString Field(const TSharedPtr<FJsonObject>& Object, const TCHAR* Name)
	{
		FString Value;
		if (Object.IsValid())
		{
			Object->TryGetStringField(Name, Value);
		}
		return Value;
	}

	FString ErrorText(const TSharedPtr<FJsonObject>& Object)
	{
		const FString Message = Field(Object, TEXT("message"));
		if (!Message.IsEmpty())
		{
			return Message;
		}
		const FString Code = Field(Object, TEXT("error"));
		return Code.IsEmpty() ? TEXT("the backend refused the request") : Code;
	}
}

ULFAccountSubsystem* ULFAccountSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}
	if (UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(WorldContextObject))
	{
		return GameInstance->GetSubsystem<ULFAccountSubsystem>();
	}
	return nullptr;
}

void ULFAccountSubsystem::Deinitialize()
{
	SignOut();
	Super::Deinitialize();
}

void ULFAccountSubsystem::SignIn(const FString& InEmail, const FString& InPassword, TFunction<void(bool, const FString&)> OnDone)
{
	const ULFBackendConfig* Config = GetDefault<ULFBackendConfig>();
	const FString BaseUrl = Config ? Config->BuildBaseUrl() : FString();
	if (BaseUrl.IsEmpty())
	{
		OnDone(false, TEXT("the backend address is not configured"));
		return;
	}

	const FString TrimmedEmail = InEmail.TrimStartAndEnd();
	if (TrimmedEmail.IsEmpty() || !TrimmedEmail.Contains(TEXT("@")) || TrimmedEmail.Contains(TEXT(" ")) || InPassword.IsEmpty())
	{
		OnDone(false, TEXT("enter an email address and a password"));
		return;
	}
	if (InPassword.Len() < 8)
	{
		// Nakama's default password minimum is 8 characters; report it here so the screen can
		// explain it without a round trip.
		OnDone(false, TEXT("the password must be at least 8 characters"));
		return;
	}

	if (Client)
	{
		Client->Disconnect();
	}
	Client = NewObject<ULFNakamaClient>(this);
	Client->Configure(BaseUrl, Config->NakamaServerKey);

	TWeakObjectPtr<ULFAccountSubsystem> WeakThis(this);
	Client->AuthenticateAndConnect(TrimmedEmail, InPassword,
		FLFNakamaAuthDone::CreateLambda([WeakThis, TrimmedEmail, OnDone](bool bSuccess, const FString& Error)
		{
			ULFAccountSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				OnDone(false, TEXT("account session closed"));
				return;
			}
			if (!bSuccess || !Self->Client || Self->Client->GetAuthToken().IsEmpty())
			{
				UE_LOG(LogLFGameplay, Warning, TEXT("LF Account: sign-in failed for '%s': %s"), *TrimmedEmail, *Error);
				OnDone(false, Error.IsEmpty() ? TEXT("sign-in failed") : Error);
				return;
			}

			Self->Email = TrimmedEmail;
			Self->UserId = Self->Client->GetUserId();
			Self->AuthToken = Self->Client->GetAuthToken();
			Self->bSignedIn = true;
			// A different account starts with no selection until its own list is loaded.
			Self->Characters.Reset();
			Self->SelectedCharacterId.Reset();
			Self->SelectedCharacterName.Reset();
			UE_LOG(LogLFGameplay, Log, TEXT("LF Account: signed in '%s' (user %s)."), *Self->Email, *Self->UserId);
			OnDone(true, FString());
		}));
}

void ULFAccountSubsystem::RefreshCharacters(TFunction<void(bool, const FString&)> OnDone)
{
	if (!Client || !IsSignedIn())
	{
		OnDone(false, TEXT("sign in first"));
		return;
	}

	TWeakObjectPtr<ULFAccountSubsystem> WeakThis(this);
	Client->CallRpc(TEXT("lf_list_characters"), TEXT("{}"),
		FLFNakamaRpcDone::CreateLambda([WeakThis, OnDone](bool bTransportOk, const FString& Payload)
		{
			ULFAccountSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				OnDone(false, TEXT("account session closed"));
				return;
			}
			const TSharedPtr<FJsonObject> Object = ParseObject(Payload);
			if (!bTransportOk || !Object.IsValid() || !Object->HasTypedField<EJson::Boolean>(TEXT("ok")))
			{
				OnDone(false, TEXT("the backend did not answer the character list"));
				return;
			}
			bool bOk = false;
			Object->TryGetBoolField(TEXT("ok"), bOk);
			if (!bOk)
			{
				OnDone(false, ErrorText(Object));
				return;
			}

			TArray<FLFCharacterSummary> Parsed;
			const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
			if (Object->TryGetArrayField(TEXT("characters"), Array) && Array)
			{
				for (const TSharedPtr<FJsonValue>& Value : *Array)
				{
					const TSharedPtr<FJsonObject>* Item = nullptr;
					if (!Value.IsValid() || !Value->TryGetObject(Item) || !Item || !Item->IsValid())
					{
						continue;
					}
					FLFCharacterSummary Summary;
					Summary.CharacterId = Field(*Item, TEXT("characterId"));
					if (!IsSafeCharacterId(Summary.CharacterId))
					{
						continue;
					}
					Summary.Name = Field(*Item, TEXT("name"));
					int32 Number = 1;
					if ((*Item)->TryGetNumberField(TEXT("level"), Number))
					{
						Summary.Level = FMath::Max(1, Number);
					}
					if ((*Item)->TryGetNumberField(TEXT("xp"), Number))
					{
						Summary.Xp = FMath::Max(0, Number);
					}
					if ((*Item)->TryGetNumberField(TEXT("seq"), Number))
					{
						Summary.Seq = FMath::Max(0, Number);
					}
					Parsed.Add(Summary);
				}
			}

			Self->Characters = MoveTemp(Parsed);

			// Keep the current selection only if the backend still lists it.
			bool bSelectionStillValid = false;
			for (const FLFCharacterSummary& Summary : Self->Characters)
			{
				if (Summary.CharacterId == Self->SelectedCharacterId)
				{
					Self->SelectedCharacterName = Summary.Name;
					bSelectionStillValid = true;
					break;
				}
			}
			if (!bSelectionStillValid)
			{
				Self->SelectedCharacterId.Reset();
				Self->SelectedCharacterName.Reset();
			}

			UE_LOG(LogLFGameplay, Log, TEXT("LF Account: character list loaded - %d character(s) for user %s."),
				Self->Characters.Num(), *Self->UserId);
			OnDone(true, FString());
		}));
}

void ULFAccountSubsystem::CreateCharacter(const FString& Name, TFunction<void(bool, const FString&)> OnDone)
{
	if (!Client || !IsSignedIn())
	{
		OnDone(false, TEXT("sign in first"));
		return;
	}

	const FString Trimmed = Name.TrimStartAndEnd();
	if (Trimmed.IsEmpty() || Trimmed.Len() > 32)
	{
		OnDone(false, TEXT("the pilot name must be 1-32 characters"));
		return;
	}

	TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
	Request->SetStringField(TEXT("name"), Trimmed);
	FString Payload;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Payload);
	FJsonSerializer::Serialize(Request, Writer);

	TWeakObjectPtr<ULFAccountSubsystem> WeakThis(this);
	Client->CallRpc(TEXT("lf_create_character"), Payload,
		FLFNakamaRpcDone::CreateLambda([WeakThis, Trimmed, OnDone](bool bTransportOk, const FString& Response)
		{
			ULFAccountSubsystem* Self = WeakThis.Get();
			if (!Self)
			{
				OnDone(false, TEXT("account session closed"));
				return;
			}
			const TSharedPtr<FJsonObject> Object = ParseObject(Response);
			if (!bTransportOk || !Object.IsValid())
			{
				OnDone(false, TEXT("the backend did not answer the character request"));
				return;
			}
			bool bOk = false;
			Object->TryGetBoolField(TEXT("ok"), bOk);
			if (!bOk)
			{
				OnDone(false, ErrorText(Object));
				return;
			}

			const TSharedPtr<FJsonObject>* Character = nullptr;
			if (!Object->TryGetObjectField(TEXT("character"), Character) || !Character || !Character->IsValid())
			{
				OnDone(false, TEXT("the backend returned no character document"));
				return;
			}
			const FString Id = Field(*Character, TEXT("characterId"));
			const FString CreatedName = Field(*Character, TEXT("name"));
			if (!IsSafeCharacterId(Id))
			{
				OnDone(false, TEXT("the backend returned an invalid character id"));
				return;
			}

			FLFCharacterSummary Summary;
			Summary.CharacterId = Id;
			Summary.Name = CreatedName.IsEmpty() ? Trimmed : CreatedName;
			int32 Number = 1;
			if ((*Character)->TryGetNumberField(TEXT("level"), Number))
			{
				Summary.Level = FMath::Max(1, Number);
			}
			if ((*Character)->TryGetNumberField(TEXT("xp"), Number))
			{
				Summary.Xp = FMath::Max(0, Number);
			}
			if ((*Character)->TryGetNumberField(TEXT("seq"), Number))
			{
				Summary.Seq = FMath::Max(0, Number);
			}
			Self->Characters.Add(Summary);
			Self->SelectCharacter(Summary.CharacterId, Summary.Name);
			UE_LOG(LogLFGameplay, Log, TEXT("LF Account: created character '%s' (%s) for user %s."),
				*Summary.Name, *Summary.CharacterId, *Self->UserId);
			OnDone(true, FString());
		}));
}

void ULFAccountSubsystem::SelectCharacter(const FString& InCharacterId, const FString& InName)
{
	if (!IsSafeCharacterId(InCharacterId))
	{
		SelectedCharacterId.Reset();
		SelectedCharacterName.Reset();
		return;
	}
	SelectedCharacterId = InCharacterId;
	SelectedCharacterName = InName;
	for (const FLFCharacterSummary& Summary : Characters)
	{
		if (Summary.CharacterId == InCharacterId)
		{
			SelectedCharacterName = Summary.Name;
			break;
		}
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LF Account: selected character %s ('%s')."),
		*SelectedCharacterId, *SelectedCharacterName);
}

void ULFAccountSubsystem::SignOut()
{
	if (Client)
	{
		Client->Disconnect();
		Client = nullptr;
	}
	Email.Reset();
	UserId.Reset();
	AuthToken.Reset();
	bSignedIn = false;
	Characters.Reset();
	SelectedCharacterId.Reset();
	SelectedCharacterName.Reset();
}
